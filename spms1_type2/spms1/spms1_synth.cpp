/*
 * MIDI Synthesizer SPMS-1 (type-2): the synth on the device, on core 1 (see spms1_synth.h for its API)
 *
 * The rest of the program, on core 0, calls that API only. This file has what the synth takes from the
 * Pico SDK: core 1, the audio output, and the flash for the programs. It is built on Arduino-Pico, which
 * has the SDK in it, or on the SDK alone ("pico_sdk/CMakeLists.txt"); what differs is where core 1 is
 * started (setup1 and loop1, or spms1_start), and what the linker script tells of the flash
 */

#pragma GCC optimize ("O3")
#if defined(__arm__)
#pragma GCC target ("thumb")
#endif  // defined(__arm__)
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-function"

#include "spms1_synth.h"

#if defined(ARDUINO)
#include <Arduino.h>
#endif  // defined(ARDUINO)
#include <pico/stdlib.h>
#include <pico/multicore.h>
#include <hardware/clocks.h>
#include <hardware/sync.h>
#include <cmath>
#include <cstring>

static spms1_config_t s_config = SPMS1_CONFIG_DEFAULT;

// The audio output: the one chosen here, or with SPMS1_PWM_AUDIO_BY_CONFIG both, one chosen by the config
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG)
#define SPMS1_AUDIO_IS_PWM (s_config.pwm_audio)
#elif defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#define SPMS1_AUDIO_IS_PWM (true)
#else  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#define SPMS1_AUDIO_IS_PWM (false)
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG)

#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#include "spms1_pico2_pwm_audio.h"
static SPMS1_PWMAudioOutput g_pwm_output;
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#include "spms1_pico2_i2s.h"
static SPMS1_I2SOutput g_i2s_output;
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)

// The programs kept by Save (NRPN 117/2), each in a 4 KB sector of the flash, below the file
// system (none, as built here) and the EEPROM's sector at the end of the flash; and the patch that
// Save kept in the EEPROM's sector before the programs, read as program #0 until #0 is saved.
#include <hardware/flash.h>
#include <hardware/structs/busctrl.h>
#include <errno.h>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>
extern "C" uint8_t __flash_binary_end;
#if defined(ARDUINO)
extern "C" uint8_t _EEPROM_start;
extern "C" uint8_t _FS_start;
#define SPMS1_PROGRAMS_END       ((uintptr_t)&_FS_start)
#define SPMS1_BEFORE_PROGRAMS    (&_EEPROM_start)
#else  // defined(ARDUINO)
// The Pico SDK alone: the same place in the flash as Arduino-Pico's by default, below its last sector, so that
// the programs saved are the same for both. A program with something else there gives another.
#if !defined(SPMS1_PROGRAMS_END_OFFSET)
#define SPMS1_PROGRAMS_END_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)
#endif  // !defined(SPMS1_PROGRAMS_END_OFFSET)
#define SPMS1_PROGRAMS_END       ((uintptr_t)XIP_BASE + SPMS1_PROGRAMS_END_OFFSET)
#endif  // defined(ARDUINO)

static uint32_t s_measured_start_us = 0;
static uint32_t s_measured_min_us   = UINT32_MAX;
static uint32_t s_measured_max_us   = 0;
static uint32_t s_measured_counted  = 0;  // 0 until the first buffer has been measured

extern "C" {

// How many GC roots the synth actually has pushed. sp_gc_roots is sized by SP_GC_STACK_MAX in
// sp_gc.h and costs 4 bytes a slot whether used or not, so this says how much of it is real.
// A plain global, not thread-local, because SP_THREADS is not defined: core 0 sees what core 1
// writes. Diagnostic only.
extern int sp_gc_nroots;

// What core 1 calls from the synth while it plays goes in RAM, as sp_Spms1_s_process_buffer does
// (spinel_rt_mcu_cold.h). From flash it would be fetched through the XIP cache, which core 0's
// MIDI and USB code shares: a burst of MIDI evicts it, and the misses land on the synth's buffer.
#define SPMS1_RAM_FUNC __attribute__((section(".time_critical.spms1")))

// The MIDI tables the synth reads, the queues of the MIDI on its way to it, and the Dump, shared with
// the simulators. The patch images are kept in the flash here, below, not in RAM.
#define SPMS1_STORAGE_PROVIDED
#define SPMS1_DUMP_PROVIDED
#define SPMS1_MIDI_QUEUE
#include "spms1_midi_state.h"
#include "spms1_midi_dump.h"
// Spms1_main and Spms1.process_buffer, Spinel's output, as the synth is run.
#include "spms1_run.h"

// The programs' sectors, SPMS1_PROGRAMS of them, below the file system: none if the sketch reaches
// them (then nothing is kept, and Save does nothing). Read where they are, through the XIP cache:
// only at power-up and at a Program Change or Load, never while the synth plays a buffer. A macro,
// not a static function, for which arduino-cli's prototypes would come out wrong here.
#define SPMS1_PROGRAMS_START (SPMS1_PROGRAMS_END - (uintptr_t)SPMS1_PROGRAMS * SPMS1_PATCH_IMAGE_SIZE)
#if defined(SPMS1_NO_SAVE)
#define spms1_programs_base() ((uint8_t*)NULL)
#else  // defined(SPMS1_NO_SAVE)
#define spms1_programs_base() \
  (((uintptr_t)&__flash_binary_end <= SPMS1_PROGRAMS_START) ? (uint8_t*)SPMS1_PROGRAMS_START : (uint8_t*)NULL)
#endif  // defined(SPMS1_NO_SAVE)

// Where they start, from the start of the flash: what a program may keep there itself ends here (spms1_script_port.c)
uint32_t spms1_flash_programs_offset(void) {
  return (uint32_t)(SPMS1_PROGRAMS_START - (uintptr_t)XIP_BASE);
}

const uint8_t* spms1_storage_data(int32_t program) {
  uint8_t* base = spms1_programs_base();
  if (!base || program < 0 || program >= SPMS1_PROGRAMS) {
    return NULL;
  }
  const uint8_t* image = base + (uint32_t)program * SPMS1_PATCH_IMAGE_SIZE;
#if defined(SPMS1_BEFORE_PROGRAMS)
  // Program #0 never written (erased, not saved nor cleared): the patch Save kept in the EEPROM's
  // sector before the programs, if any.
  if (program == 0 && image[0] == 0xFF && image[1] == 0xFF && image[2] == 0xFF && image[3] == 0xFF &&
      spms1_patch_image_valid(SPMS1_BEFORE_PROGRAMS)) {
    return SPMS1_BEFORE_PROGRAMS;
  }
#endif  // defined(SPMS1_BEFORE_PROGRAMS)
  return image;
}

// What of an image is written: the header and the payload, in the flash's pages of 256 bytes; the
// rest of the sector is erased, 0xFF, which an image does not read.
#define SPMS1_PATCH_IMAGE_WRITTEN \
  ((SPMS1_PATCH_IMAGE_HEADER + SPMS1_PATCH_IMAGE_CATEGORIES * 128 + SPMS1_PATCH_IMAGE_TAIL + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE)

// A Save (or a Clear) on its way to the flash: core 1 asks for it, with the output faded out, and core 0
// writes it (spms1_task). The flash gives nothing while it is written, code or data, so from here to
// the end of the write core 1 keeps to what is in RAM: it makes its buffers, and takes no MIDI and puts no
// program on (get_midi_storing), as the code for these is in the flash.
static int32_t        s_storage_program = 0;
static const uint8_t* s_storage_image = NULL;
static uint32_t       s_storage_waiting = 0;  // set by core 1 last, and cleared by core 0 last

// The same for a write that is the program's own, on core 0 (spms1_flash_begin and spms1_flash_end): from the
// call that finds s_flash_hold set, core 1 keeps to what is in RAM, and says so with s_flash_held. Each time
// has its own number, so that a late answer to the one before is not taken for this one's.
static uint32_t s_flash_hold = 0;
static uint32_t s_flash_held = 0;

SPMS1_RAM_FUNC void spms1_storage_write(int32_t program, const uint8_t* image) {
#if defined(SPMS1_NO_SAVE)
  return;
#endif  // defined(SPMS1_NO_SAVE)
  s_storage_program = program;
  s_storage_image = image;
  __atomic_store_n(&s_storage_waiting, 1, __ATOMIC_RELEASE);
}

SPMS1_RAM_FUNC int32_t get_midi_storing(void) {
  uint32_t flash_hold = __atomic_load_n(&s_flash_hold, __ATOMIC_ACQUIRE);
  if (flash_hold) {
    __atomic_store_n(&s_flash_held, flash_hold, __ATOMIC_RELEASE);
    return 1;
  }
  return (int32_t)__atomic_load_n(&s_storage_waiting, __ATOMIC_ACQUIRE);
}

// Core 0: the program's sector, erased and written only if it holds another image. It stops this core, its
// interrupts included, for about 50-100 ms, as the EEPROM's commit does, but not core 1.
int spms1_task(void) {
  if (!__atomic_load_n(&s_storage_waiting, __ATOMIC_ACQUIRE)) {
    return 0;
  }
  int written = 0;
  uint8_t* base = spms1_programs_base();
  if (base && s_storage_program >= 0 && s_storage_program < SPMS1_PROGRAMS) {
    uint8_t* sector = base + (uint32_t)s_storage_program * SPMS1_PATCH_IMAGE_SIZE;
    if (memcmp(sector, s_storage_image, SPMS1_PATCH_IMAGE_WRITTEN) != 0) {
      uint32_t offset = (uint32_t)((uintptr_t)sector - (uintptr_t)XIP_BASE);
      uint32_t interrupts_were = save_and_disable_interrupts();
      flash_range_erase(offset, SPMS1_PATCH_IMAGE_SIZE);
      flash_range_program(offset, s_storage_image, SPMS1_PATCH_IMAGE_WRITTEN);
      restore_interrupts(interrupts_were);
      written = 1;
    }
  }
  __atomic_store_n(&s_storage_waiting, 0, __ATOMIC_RELEASE);
  return written;
}

uint32_t g_sample_rate             = 48000;
uint32_t g_audio_buffers           = 2;
uint32_t g_audio_buffer_words      = 64;

void set_sample_rate(uint32_t sample_rate) {
  g_sample_rate = sample_rate;
}

uint32_t get_sample_rate() {
  return g_sample_rate;
}

void set_audio_buffers(uint32_t audio_buffers) {
  g_audio_buffers = audio_buffers;
}

uint32_t get_audio_buffers() {
  return g_audio_buffers;
}

void set_audio_buffer_words(uint32_t audio_buffer_words) {
  g_audio_buffer_words = audio_buffer_words;
}

uint32_t get_audio_buffer_words() {
  return g_audio_buffer_words;
}

void start_audio() {
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  if (SPMS1_AUDIO_IS_PWM) {
    g_pwm_output.setPins(s_config.pwm_l_pin, s_config.pwm_r_pin);
    gpio_set_drive_strength(s_config.pwm_l_pin, GPIO_DRIVE_STRENGTH_12MA);
    gpio_set_drive_strength(s_config.pwm_r_pin, GPIO_DRIVE_STRENGTH_12MA);
    g_pwm_output.setBufferFrames(g_audio_buffers * g_audio_buffer_words);
    g_pwm_output.begin(g_sample_rate);
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  if (!SPMS1_AUDIO_IS_PWM) {
    if (!s_config.keep_system_clock) {
      g_i2s_output.setSysClk(g_sample_rate);
    }
    g_i2s_output.setFrequency(g_sample_rate);
    g_i2s_output.setDATA(s_config.i2s_data_pin);
    g_i2s_output.setBCLK(s_config.i2s_bclk_pin);
    g_i2s_output.setBufferFrames(g_audio_buffers * g_audio_buffer_words);
    g_i2s_output.begin();

    if (s_config.i2s_mute_off_pin >= 0) {
      gpio_init(s_config.i2s_mute_off_pin);
      gpio_set_dir(s_config.i2s_mute_off_pin, GPIO_OUT);
      gpio_put(s_config.i2s_mute_off_pin, true);
    }
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
}

void stop_audio() {
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  if (SPMS1_AUDIO_IS_PWM) {
    g_pwm_output.end();
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  if (!SPMS1_AUDIO_IS_PWM) {
    g_i2s_output.end();
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
}

SPMS1_RAM_FUNC void write_to_audio_buffer(float l, float r) {
  // Clamped, where fminf and fmaxf are an instruction each, then truncated, which is one too where
  // a rounding is a call to lroundf; the half bit of a 24-bit sample it gives away is below anything
  // the output shows.
  int32_t clamped_l = static_cast<int32_t>(std::fminf(std::fmaxf(l * 8388607.0f, -8388608.0f), 8388607.0f));
  int32_t clamped_r = static_cast<int32_t>(std::fminf(std::fmaxf(r * 8388607.0f, -8388608.0f), 8388607.0f));
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  if (SPMS1_AUDIO_IS_PWM) {
    g_pwm_output.write24(clamped_l << 8, clamped_r << 8);
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  if (!SPMS1_AUDIO_IS_PWM) {
    g_i2s_output.write24(clamped_l << 8, clamped_r << 8);
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
}

#if defined(SPMS1_PWM_AUDIO_BY_CONFIG)
// Core 0 changes the audio output (spms1_set_audio) while core 1 waits here, between two buffers
static uint32_t s_audio_hold = 0;
static uint32_t s_audio_held = 0;

SPMS1_RAM_FUNC static void __attribute__((noinline)) wait_for_audio(void) {
  __atomic_store_n(&s_audio_held, 1, __ATOMIC_RELEASE);
  while (__atomic_load_n(&s_audio_hold, __ATOMIC_ACQUIRE)) {
    tight_loop_contents();
  }
  __atomic_store_n(&s_audio_held, 0, __ATOMIC_RELEASE);
}
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG)

// The first thing of a buffer
SPMS1_RAM_FUNC void start_debug_measure(void) {
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG)
  if (__atomic_load_n(&s_audio_hold, __ATOMIC_ACQUIRE)) {
    wait_for_audio();
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG)
  s_measured_start_us = time_us_32();  // micros() is in flash
}

SPMS1_RAM_FUNC void stop_debug_measure(void) {
  uint32_t debug_measurement_end_us = time_us_32();
  uint32_t debug_measurement_elapsed_us = debug_measurement_end_us - s_measured_start_us;
  // The first buffer runs cold and would fix a maximum that never comes down again, so it is
  // multiplied out rather than skipped, keeping both updates branchless.
  s_measured_min_us -= s_measured_counted *
                                (debug_measurement_elapsed_us < s_measured_min_us) *
                                (s_measured_min_us - debug_measurement_elapsed_us);
  s_measured_max_us += s_measured_counted *
                                (debug_measurement_elapsed_us > s_measured_max_us) *
                                (debug_measurement_elapsed_us - s_measured_max_us);
  s_measured_counted = 1;
}

}

// ---- Core 1 ----

// memset for the synth core, in RAM (spinel_rt_mcu_head.h). Not to be made a call of memset itself.
extern "C" __attribute__((section(".time_critical.spms1"), optimize("no-tree-loop-distribute-patterns")))
void* spms1_ram_memset(void* to, int value, size_t size) {
  uint8_t* p = static_cast<uint8_t*>(to);
  uint8_t* const end = p + size;
  const uint32_t word = static_cast<uint8_t>(value) * 0x01010101u;
  while (p != end && (reinterpret_cast<uintptr_t>(p) & 3)) {
    *p++ = static_cast<uint8_t>(value);
  }
  while (end - p >= 4) {
    *reinterpret_cast<uint32_t __attribute__((may_alias))*>(p) = word;
    p += 4;
  }
  while (p != end) {
    *p++ = static_cast<uint8_t>(value);
  }
  return to;
}

static uint8_t s_start = 0;  // 1 once spms1_start is called, which then waits for s_ready
static uint8_t s_ready = 0;

static void core1_setup() {
  // The synth runs on this core, with flush-to-zero: a denormal result is 0.0, so a smoothing stage
  // or a decaying state heading for 0.0 lands on it rather than sinking into the denormals (see
  // Dsp.smooth in spms1_dsp.rb). FPSCR is per core, so it is set here, ahead of Spms1_main.
  uint32_t fpscr;
  __asm volatile("vmrs %0, fpscr" : "=r"(fpscr));
  fpscr |= (1u << 24);  // FZ
  __asm volatile("vmsr fpscr, %0" : : "r"(fpscr));

  // Where two of the cores and the DMA reach for one bank of SRAM in the same cycle, this core goes
  // first, so what core 0 does (a Ruby VM, say) does not hold the synth up; core 0 and the DMA wait
  // for a free cycle (RP2350 Datasheet, 2.1.1. Bus priority)
  hw_set_bits(&busctrl_hw->priority, BUSCTRL_BUS_PRIORITY_PROC1_BITS);

  // The modules, which Spms1_main allocates, go to SRAM4-7 (from 0x20040000), away from the code this
  // core runs and what core 0 uses, in SRAM0-3: banks apart are read in the same cycle. The heap starts
  // after the static data, at about that address: what is left before it is held for as long as this takes
  const uint32_t upper_sram = SRAM4_BASE;
  uint32_t heap_top = reinterpret_cast<uint32_t>(sbrk(0));
  void* held = (heap_top < upper_sram) ? malloc(upper_sram - heap_top) : NULL;

  // The synth set up, on this core: its modules, the default patch, and the audio output started.
  Spms1_main();
  free(held);
  __atomic_store_n(&s_ready, 1, __ATOMIC_RELEASE);
}

// A Ruby raise out of the synth, its class name and message, for the status; core 1 stops there.
static const char* volatile s_raise_class = NULL;
static const char* volatile s_raise_message = NULL;

SPMS1_RAM_FUNC static void core1_stop() {
  for (;;) {
    __asm volatile("nop");
  }
}

static void core1_run() {
  // Buffer after buffer, all from RAM: write_to_audio_buffer waits while the output is full. It comes
  // back only when the synth raised.
  const char* cls;
  const char* msg;
  spms1_process_buffers(&cls, &msg);
  s_raise_message = msg;
  s_raise_class = cls;
  core1_stop();
}

#if defined(ARDUINO)

// Arduino-Pico starts core 1 by itself, at power-up
void setup1() {
  while (!__atomic_load_n(&s_start, __ATOMIC_ACQUIRE)) {
    tight_loop_contents();
  }
  core1_setup();
}

void loop1() {
  core1_run();
}

#else  // defined(ARDUINO)

// What the C library asks for the file functions of Spinel's runtime, and the SDK leaves out: no files here
extern "C" __attribute__((weak)) int _stat(const char* path, struct stat* st) {
  (void)path;
  (void)st;
  errno = ENOSYS;
  return -1;
}

static void core1_main() {
  core1_setup();
  core1_run();
}

// Core 1's stack is of 4 KB, as with Arduino-Pico: the SDK's own, in SCRATCH_X, if PICO_CORE1_STACK_SIZE says
// that it is as large (by default it is of 2 KB), or else one here
#define SPMS1_CORE1_STACK_SIZE (4096)
#if PICO_CORE1_STACK_SIZE < SPMS1_CORE1_STACK_SIZE
static uint32_t s_core1_stack[SPMS1_CORE1_STACK_SIZE / sizeof(uint32_t)] __attribute__((aligned(8)));
#endif  // PICO_CORE1_STACK_SIZE < SPMS1_CORE1_STACK_SIZE

static void launch_core1() {
#if PICO_CORE1_STACK_SIZE < SPMS1_CORE1_STACK_SIZE
  multicore_launch_core1_with_stack(core1_main, s_core1_stack, sizeof(s_core1_stack));
#else  // PICO_CORE1_STACK_SIZE < SPMS1_CORE1_STACK_SIZE
  multicore_launch_core1(core1_main);
#endif  // PICO_CORE1_STACK_SIZE < SPMS1_CORE1_STACK_SIZE
}

#endif  // defined(ARDUINO)

// ---- The API, for core 0 ----

#define SPMS1_START_TIMEOUT_MS (5000)

int spms1_start(const spms1_config_t* config) {
  if (!s_start) {
    if (config) {
      s_config = *config;
    }
    __atomic_store_n(&s_start, 1, __ATOMIC_RELEASE);
#if !defined(ARDUINO)
    launch_core1();
#endif  // !defined(ARDUINO)
  }
  uint32_t start_us = time_us_32();
  while (!__atomic_load_n(&s_ready, __ATOMIC_ACQUIRE)) {
    if (time_us_32() - start_us > SPMS1_START_TIMEOUT_MS * 1000u) {
      return 0;
    }
    sleep_ms(1);
  }
  return 1;
}

#if defined(SPMS1_PWM_AUDIO_BY_CONFIG)
#define SPMS1_AUDIO_HOLD_TIMEOUT_US (100000)

static bool same_audio(const spms1_config_t* a, const spms1_config_t* b) {
  if (a->pwm_audio != b->pwm_audio) {
    return false;
  }
  return a->pwm_audio ? (a->pwm_l_pin == b->pwm_l_pin && a->pwm_r_pin == b->pwm_r_pin)
                      : (a->i2s_data_pin == b->i2s_data_pin && a->i2s_bclk_pin == b->i2s_bclk_pin &&
                         a->i2s_mute_off_pin == b->i2s_mute_off_pin);
}

static void let_pin_go(int32_t pin) {
  if (pin >= 0) {
    gpio_set_drive_strength(pin, GPIO_DRIVE_STRENGTH_4MA);  // as after a reset
    gpio_deinit(pin);
  }
}

int spms1_set_audio(const spms1_config_t* config) {
  if (!__atomic_load_n(&s_ready, __ATOMIC_ACQUIRE) || s_raise_class) {
    return 0;
  }
  if (same_audio(config, &s_config)) {
    return 1;
  }
  __atomic_store_n(&s_audio_hold, 1, __ATOMIC_RELEASE);
  uint32_t start_us = time_us_32();
  while (!__atomic_load_n(&s_audio_held, __ATOMIC_ACQUIRE)) {
    if (time_us_32() - start_us > SPMS1_AUDIO_HOLD_TIMEOUT_US) {
      __atomic_store_n(&s_audio_hold, 0, __ATOMIC_RELEASE);
      return 0;
    }
  }
  if (!s_config.pwm_audio && s_config.i2s_mute_off_pin >= 0) {
    gpio_put(s_config.i2s_mute_off_pin, false);
  }
  stop_audio();
  if (s_config.pwm_audio) {
    let_pin_go(s_config.pwm_l_pin);
    let_pin_go(s_config.pwm_r_pin);
  } else {
    let_pin_go(s_config.i2s_data_pin);
    let_pin_go(s_config.i2s_bclk_pin);
    let_pin_go(s_config.i2s_bclk_pin + 1);
    let_pin_go(s_config.i2s_mute_off_pin);
  }
  s_config = *config;
  s_config.keep_system_clock = 1;  // what runs by now has its speed from it
  start_audio();
  __atomic_store_n(&s_audio_hold, 0, __ATOMIC_RELEASE);
  while (__atomic_load_n(&s_audio_held, __ATOMIC_ACQUIRE)) {
    tight_loop_contents();
  }
  return 1;
}
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG)

#define SPMS1_FLASH_BEGIN_TIMEOUT_US (20000)

void spms1_flash_begin(void) {
  if (!__atomic_load_n(&s_ready, __ATOMIC_ACQUIRE) || s_raise_class) {
    return;
  }
  static uint32_t s_number = 0;
  s_number += (s_number == UINT32_MAX) ? 2 : 1;  // never 0
  __atomic_store_n(&s_flash_hold, s_number, __ATOMIC_SEQ_CST);
  uint32_t start_us = time_us_32();
  while (__atomic_load_n(&s_flash_held, __ATOMIC_ACQUIRE) != s_number && time_us_32() - start_us < SPMS1_FLASH_BEGIN_TIMEOUT_US) {
    tight_loop_contents();
  }
}

void spms1_flash_end(void) {
  __atomic_store_n(&s_flash_hold, 0, __ATOMIC_RELEASE);
}

void spms1_get_status(spms1_status_t* status) {
  // Both cleared on every call, so the pair brackets the buffers since the last one rather than
  // since the start. min is the uncontended compute time, max is what the deadline is about, and the
  // gap between them is interference from core 0 and interrupts.
  status->min_us = s_measured_min_us;
  status->max_us = s_measured_max_us;
  s_measured_min_us = UINT32_MAX;
  s_measured_max_us = 0;
  status->budget_us = (uint32_t)((uint64_t)g_audio_buffer_words * 1000000 / g_sample_rate);
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  if (SPMS1_AUDIO_IS_PWM) {
    status->underruns = g_pwm_output.getUnderruns();
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#if defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  if (!SPMS1_AUDIO_IS_PWM) {
    status->underruns = g_i2s_output.getUnderruns();
  }
#endif  // defined(SPMS1_PWM_AUDIO_BY_CONFIG) || !defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  status->midi_waiting_max = g_spms1_midi_queue_max;
  g_spms1_midi_queue_max = 0;
  status->system_clock_khz = clock_get_hz(clk_sys) / 1000;
  status->gc_roots = sp_gc_nroots;
  status->raise_class = s_raise_class;
  status->raise_message = s_raise_message;
}

// The name of the patch the synth has (program -1; channel 1, as the synth plays), or of one of the
// programs #0-7 kept, "---" for one not kept or not readable by this sketch (the magic, the layout and the
// spec hash, not the hash of the payload, read from the flash). For Debug Print, not in the API yet.
extern "C" void spms1_get_patch_name(int32_t program, char* name) {
  const uint8_t* from = g_spms1_patch_name[0];
  if (program >= 0) {
    const uint8_t* image = spms1_storage_data(program);
    uint32_t readable = image && image[0] == 'S' && image[1] == 'P' && image[2] == 'M' && image[3] == '2' &&
                        image[4] == SPMS1_PATCH_IMAGE_VERSION && spms1_get_u32(image + 16) == SPMS1_PATCH_SPEC_HASH;
    from = readable ? image + SPMS1_PATCH_IMAGE_HEADER + SPMS1_NRPN_SIZE + 128 + SPMS1_RUN_ORDER_SIZE : NULL;
  }
  for (uint32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
    uint8_t c = from ? from[i] : (uint8_t)((i < 3) ? '-' : ' ');
    name[i] = (c >= 0x20 && c <= 0x7E) ? (char)c : ' ';
  }
}
