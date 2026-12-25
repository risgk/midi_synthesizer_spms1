/*
 * MIDI Synthesizer SPMS-1 (type-2)
 */

#pragma GCC optimize ("O3")
#if defined(ARDUINO_ARCH_RP2040)
#pragma GCC target ("thumb")
#endif  // defined(ARDUINO_ARCH_RP2040)
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-function"

#define SPMS1_USE_DEBUG_PRINT
#define SPMS1_USE_USB_MIDI                  // Select USB Stack: "Adafruit TinyUSB" in the Arduino IDE "Tools" menu
#define SPMS1_USE_UART_MIDI

#define SPMS1_UART_MIDI_SPEED               (31250)

#define SPMS1_DEBUG_PRINT_USE_USB_SERIAL    // USB CDC, next to USB MIDI; comment out for UART0 on GP0 and GP1

#if defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
#define SPMS1_DEBUG_PRINT_SERIAL            g_debug_print_buffer  // Transferred to USB CDC by loop()
#else  // defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
#define SPMS1_DEBUG_PRINT_SERIAL            Serial1
#define SPMS1_DEBUG_PRINT_TX_PIN            (0)
#define SPMS1_DEBUG_PRINT_RX_PIN            (1)
#endif  // defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)

// SerialPIO takes any two pins, where a hardware UART fixes TX to one and RX to the other
#define SPMS1_UART_MIDI_SERIAL              g_uart_midi_serial
#define SPMS1_UART_MIDI_TX_PIN              (4)
#define SPMS1_UART_MIDI_RX_PIN              (5)

// for Pimoroni Pico Audio Pack (PIM544)
#define SPMS1_I2S_DAC_MUTE_OFF_PIN          (22)  // Comment out if GP22 is used for something else
#define SPMS1_I2S_DATA_PIN                  (9)
#define SPMS1_I2S_BCLK_PIN                  (10)  // LRCLK is SPMS1_I2S_BCLK_PIN + 1
#define SPMS1_I2S_SWAP_LEFT_AND_RIGHT       (false)
//#define SPMS1_I2S_USE_153_6_MHZ             // Overclocks the RP2350, for a BCLK with no jitter (see README.md)

//#define SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S

// for Pimoroni Pico VGA Demo Base (PIM553)
#define SPMS1_PWM_AUDIO_L_PIN               (28)
#define SPMS1_PWM_AUDIO_R_PIN               (27)

////////////////////////////////////////////////////////////////

#include <cmath>

#include <MIDI.h>
struct MySettings : public midi::DefaultSettings {
  static const long BaudRate = SPMS1_UART_MIDI_SPEED;
  static const bool HandleNullVelocityNoteOnAsNoteOff = false;
};

#if defined(SPMS1_USE_USB_MIDI)
#include <Adafruit_TinyUSB.h>
#include <pico/mutex.h>
Adafruit_USBD_MIDI usbd_midi;
// __usb_mutex is internal to the Adafruit TinyUSB Library (Adafruit_TinyUSB_rp2040.cpp), not its
// API. The library's IRQ on core 0 runs tud_task() only when it can take this mutex, but
// Adafruit_USBD_MIDI and Adafruit_USBD_CDC call TinyUSB without it. An IRQ that lands while one
// of them holds a TinyUSB internal mutex waits for it forever, so loop() holds __usb_mutex
// around them to make the IRQ skip. A rename in the library shows up as a link error.
extern mutex_t __usb_mutex;
MIDI_CREATE_CUSTOM_INSTANCE(Adafruit_USBD_MIDI, usbd_midi, USB_MIDI, MySettings);
#endif  // defined(SPMS1_USE_USB_MIDI)

#if defined(SPMS1_USE_UART_MIDI)
SerialPIO g_uart_midi_serial(SPMS1_UART_MIDI_TX_PIN, SPMS1_UART_MIDI_RX_PIN, 256);  // FIFO: 256 bytes, to absorb bursts
MIDI_CREATE_CUSTOM_INSTANCE(HardwareSerial, SPMS1_UART_MIDI_SERIAL, UART_MIDI, MySettings);
#endif

#if defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#include "spms1_pico2_pwm_audio.h"
SPMS1_PWMAudioOutput g_pwm_output(SPMS1_PWM_AUDIO_L_PIN, SPMS1_PWM_AUDIO_R_PIN);
#else  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#include "spms1_pico2_i2s.h"
SPMS1_I2SOutput g_i2s_output;
#endif  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)

// The programs kept by Save (NRPN 117/2), each in a 4 KB sector of the flash, below the file
// system (none, as built here) and the EEPROM's sector at the end of the flash; and the patch that
// Save kept in the EEPROM's sector before the programs, read as program #0 until #0 is saved.
#include <hardware/flash.h>
#include <hardware/structs/busctrl.h>
#include <malloc.h>
#include <unistd.h>
extern "C" uint8_t _EEPROM_start;
extern "C" uint8_t _FS_start;
extern "C" uint8_t __flash_binary_end;

#if defined(SPMS1_USE_DEBUG_PRINT) && defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
// Collects one report so that it goes to USB CDC whole or not at all. A plain Serial.print would
// wait for room in the CDC FIFO, and with __usb_mutex held nothing would ever make that room.
class SPMS1_DebugPrintBuffer : public Print {
  uint8_t m_buffer[256];  // A report must fit, and so must CFG_TUD_CDC_TX_BUFSIZE (256)
  size_t  m_length = 0;

public:
  virtual size_t write(uint8_t c) {
    if (m_length == sizeof(m_buffer)) {
      return 0;
    }
    m_buffer[m_length++] = c;
    return 1;
  }

  using Print::write;

  // Drops the report if the host is not reading
  template <typename T>
  void transfer_to(T& output) {
    if (output.availableForWrite() >= static_cast<int>(m_length)) {
      output.write(m_buffer, m_length);
      output.flush();
    }
    m_length = 0;
  }
};
SPMS1_DebugPrintBuffer g_debug_print_buffer;
#endif  // defined(SPMS1_USE_DEBUG_PRINT) && defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)

uint32_t g_debug_measurement_start_us = 0;
uint32_t g_debug_measurement_min_us   = UINT32_MAX;
uint32_t g_debug_measurement_max_us   = 0;
uint32_t g_debug_measurement_counted  = 0;  // 0 until the first buffer has been measured

void handleNoteOn(byte channel, byte pitch, byte velocity);
void handleNoteOff(byte channel, byte pitch, byte velocity);
void handleControlChange(byte channel, byte number, byte value);
void handleProgramChange(byte channel, byte number);
void handlePitchBend(byte channel, int bend);
void handleSystemExclusive(byte* array, unsigned size);

// Arduino's prototype generator puts its prototypes before the first function defined, so one must
// come before extern "C", or setup() and loop() get C linkage and Arduino.h rejects them.
[[maybe_unused]] static void keep_prototypes_out_of_extern_c() {}

extern "C" {


// How many GC roots the synth actually has pushed. sp_gc_roots is sized by SP_GC_STACK_MAX in
// sp_gc.h and costs 4 bytes a slot whether used or not, so this says how much of it is real.
// A plain global, not thread-local, because SP_THREADS is not defined: core 0 sees what core 1
// writes. Diagnostic only.
extern int sp_gc_nroots;

// What core 1 calls from the synth while it plays goes in RAM, as sp_Spms1_s_process_buffer does
// (spinel_rt_mcu_cold.h). From flash it would be fetched through the XIP cache, which core 0's
// MIDI and USB code shares: a burst of MIDI evicts it, and the misses land on the synth's buffer.
#if defined(ARDUINO_ARCH_RP2040)
#define SPMS1_RAM_FUNC __attribute__((section(".time_critical.spms1")))
#else
#define SPMS1_RAM_FUNC
#endif

// The MIDI tables the synth reads, and the handlers that fill them, shared with the simulators.
// The patch images are kept in the flash here, below, not in RAM.
#define SPMS1_STORAGE_PROVIDED
#define SPMS1_DUMP_PROVIDED
// The handlers in Ruby, run by mruby/c on this core (spms1_control.c), in place of the C ones.
#define SPMS1_CONTROL_MRUBYC
#include "spms1_midi_state.h"
void spms1_control_init(void);
extern volatile int32_t g_spms1_control_failed;
extern uint32_t g_spms1_control_max_us;

// The clock the time of a message in the handlers is measured by, for Debug Print.
uint32_t spms1_control_clock_us(void) {
  return time_us_32();
}
// Spms1_main and Spms1.process_buffer, Spinel's output, as the sketch runs them.
#include "spms1_run.h"

// Dump (NRPN 117/6, see spms1_midi_state.h): asked here, by the port that it came from (1: USB MIDI,
// 2: UART MIDI, as the handlers of each set g_spms1_midi_rx_port before they pass a message on), and
// sent by loop(), a part a loop (spms1ProcessDump). One asked while one is being sent is ignored.
uint8_t g_spms1_midi_rx_port = 0;
uint8_t g_spms1_dump_ports   = 0;  // 0 while none is being sent
uint8_t g_spms1_dump_ch      = 0;

void spms1_request_dump(uint8_t midi_ch) {
  if (g_spms1_dump_ports != 0 || midi_ch >= 16) {
    return;
  }
  g_spms1_dump_ch    = midi_ch;
  g_spms1_dump_ports = g_spms1_midi_rx_port ? g_spms1_midi_rx_port : 3;
}

// The programs' sectors, SPMS1_PROGRAMS of them, below the file system: none if the sketch reaches
// them (then nothing is kept, and Save does nothing). Read where they are, through the XIP cache:
// only at power-up and at a Program Change or Load, never while the synth plays a buffer. A macro,
// not a static function, for which arduino-cli's prototypes would come out wrong here.
#define SPMS1_PROGRAMS_START ((uintptr_t)&_FS_start - (uintptr_t)SPMS1_PROGRAMS * SPMS1_PATCH_IMAGE_SIZE)
#define spms1_programs_base() \
  (((uintptr_t)&__flash_binary_end <= SPMS1_PROGRAMS_START) ? (uint8_t*)SPMS1_PROGRAMS_START : (uint8_t*)NULL)

const uint8_t* spms1_storage_data(int32_t program) {
  uint8_t* base = spms1_programs_base();
  if (!base || program < 0 || program >= SPMS1_PROGRAMS) {
    return NULL;
  }
  const uint8_t* image = base + (uint32_t)program * SPMS1_PATCH_IMAGE_SIZE;
  // Program #0 never written (erased, not saved nor cleared): the patch Save kept in the EEPROM's
  // sector before the programs, if any.
  if (program == 0 && image[0] == 0xFF && image[1] == 0xFF && image[2] == 0xFF && image[3] == 0xFF &&
      spms1_patch_image_valid(&_EEPROM_start)) {
    return &_EEPROM_start;
  }
  return image;
}

// What of an image is written: the header and the payload, in the flash's pages of 256 bytes; the
// rest of the sector is erased, 0xFF, which an image does not read.
#define SPMS1_PATCH_IMAGE_WRITTEN \
  ((SPMS1_PATCH_IMAGE_HEADER + SPMS1_PATCH_IMAGE_CATEGORIES * 128 + SPMS1_PATCH_IMAGE_TAIL + FLASH_PAGE_SIZE - 1) / FLASH_PAGE_SIZE * FLASH_PAGE_SIZE)

// Called by the synth on core 1, with the output faded out, to write a program to the flash: the
// whole ring buffer and a little more of silence first, since the DMA keeps playing the ring
// while the flash is written; then the program's sector, erased and written only if it holds
// another image, which stops core 0 (the MIDI) for the erase and the program, about 50-100 ms, as
// the EEPROM's commit does; and the writer resynced after, as it stopped longer than the ring lasts.
void spms1_storage_write(int32_t program, const uint8_t* image) {
  uint8_t* base = spms1_programs_base();
  if (!base || program < 0 || program >= SPMS1_PROGRAMS) {
    return;
  }
  uint8_t* sector = base + (uint32_t)program * SPMS1_PATCH_IMAGE_SIZE;
  if (memcmp(sector, image, SPMS1_PATCH_IMAGE_WRITTEN) == 0) {
    return;
  }
#if defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  SPMS1_AudioRingBuffer& output = g_pwm_output;
#else  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  SPMS1_AudioRingBuffer& output = g_i2s_output;
#endif  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
  for (uint32_t i = 0; i < output.getBufferFrames() + 8; ++i) {
    output.writeSilence();
  }
  uint32_t offset = (uint32_t)((uintptr_t)sector - (uintptr_t)XIP_BASE);
  noInterrupts();
  rp2040.idleOtherCore();
  flash_range_erase(offset, SPMS1_PATCH_IMAGE_SIZE);
  flash_range_program(offset, image, SPMS1_PATCH_IMAGE_WRITTEN);
  rp2040.resumeOtherCore();
  interrupts();
  output.resync();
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

#if defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)

void start_audio() {
  pinMode(SPMS1_PWM_AUDIO_L_PIN, OUTPUT_12MA);
  pinMode(SPMS1_PWM_AUDIO_R_PIN, OUTPUT_12MA);
  g_pwm_output.setBufferFrames(g_audio_buffers * g_audio_buffer_words);
  g_pwm_output.begin(g_sample_rate);
}

void stop_audio() {
}

SPMS1_RAM_FUNC void write_to_audio_buffer(float l, float r) {
  // Clamped, where fminf and fmaxf are an instruction each, then truncated, which is one too where
  // a rounding is a call to lroundf; the half bit of a 24-bit sample it gives away is below anything
  // the output shows.
  int32_t clamped_l = static_cast<int32_t>(std::fminf(std::fmaxf(l * 8388607.0f, -8388608.0f), 8388607.0f));
  int32_t clamped_r = static_cast<int32_t>(std::fminf(std::fmaxf(r * 8388607.0f, -8388608.0f), 8388607.0f));
  g_pwm_output.write24(clamped_l << 8, clamped_r << 8);
}

#else  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)

void start_audio() {
#if defined(SPMS1_I2S_USE_153_6_MHZ)
  g_i2s_output.setSysClk(g_sample_rate);
#endif  // defined(SPMS1_I2S_USE_153_6_MHZ)
  g_i2s_output.setFrequency(g_sample_rate);
  g_i2s_output.setDATA(SPMS1_I2S_DATA_PIN);
  g_i2s_output.setBCLK(SPMS1_I2S_BCLK_PIN);
  g_i2s_output.setBufferFrames(g_audio_buffers * g_audio_buffer_words);
  g_i2s_output.begin();

#if defined(SPMS1_I2S_DAC_MUTE_OFF_PIN)
  pinMode(SPMS1_I2S_DAC_MUTE_OFF_PIN, OUTPUT);
  digitalWrite(SPMS1_I2S_DAC_MUTE_OFF_PIN, HIGH);
#endif  // defined(SPMS1_I2S_DAC_MUTE_OFF_PIN)
}

void stop_audio() {
  g_i2s_output.end();
}

SPMS1_RAM_FUNC void write_to_audio_buffer(float l, float r) {
  // Clamped, where fminf and fmaxf are an instruction each, then truncated, which is one too where
  // a rounding is a call to lroundf; the half bit of a 24-bit sample it gives away is below anything
  // the output shows.
  int32_t clamped_l = static_cast<int32_t>(std::fminf(std::fmaxf(l * 8388607.0f, -8388608.0f), 8388607.0f));
  int32_t clamped_r = static_cast<int32_t>(std::fminf(std::fmaxf(r * 8388607.0f, -8388608.0f), 8388607.0f));
  g_i2s_output.write24(clamped_l << 8, clamped_r << 8);
}

#endif  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)

SPMS1_RAM_FUNC void start_debug_measure(void) {
#if defined(SPMS1_USE_DEBUG_PRINT)
  g_debug_measurement_start_us = time_us_32();  // micros() is in flash
#endif  // defined(SPMS1_USE_DEBUG_PRINT)
}

SPMS1_RAM_FUNC void stop_debug_measure(void) {
#if defined(SPMS1_USE_DEBUG_PRINT)
  uint32_t debug_measurement_end_us = time_us_32();
  uint32_t debug_measurement_elapsed_us = debug_measurement_end_us - g_debug_measurement_start_us;
  // The first buffer runs cold and would fix a maximum that never comes down again, so it is
  // multiplied out rather than skipped, keeping both updates branchless.
  g_debug_measurement_min_us -= g_debug_measurement_counted *
                                (debug_measurement_elapsed_us < g_debug_measurement_min_us) *
                                (g_debug_measurement_min_us - debug_measurement_elapsed_us);
  g_debug_measurement_max_us += g_debug_measurement_counted *
                                (debug_measurement_elapsed_us > g_debug_measurement_max_us) *
                                (debug_measurement_elapsed_us - g_debug_measurement_max_us);
  g_debug_measurement_counted = 1;
#endif  // defined(SPMS1_USE_DEBUG_PRINT)
}

}

// The parts of a Dump, a part a loop (about 1 ms): the run order (32 slots), the other entries of
// the patch (g_spms1_patch_entries), each as NRPN (CC 99 only when the category changes, CC 98 and
// CC 6), then the values of the CCs that the controls have, a CC each, then the name, a SysEx.
// For UART MIDI, a part (the name's is the longest) is kept in a buffer, and goes to the FIFO of
// SerialPIO, of 8 bytes, as there is room, so that loop() never waits for it.
#define SPMS1_DUMP_RUN_ORDER (SPMS1_RUN_ORDER_SIZE)
#define SPMS1_DUMP_ENTRIES   (SPMS1_DUMP_RUN_ORDER + (int32_t)(sizeof(g_spms1_patch_entries) / sizeof(g_spms1_patch_entries[0])))
#define SPMS1_DUMP_CCS       (SPMS1_DUMP_ENTRIES + 128)

#if defined(SPMS1_USE_UART_MIDI)
uint8_t g_spms1_uart_dump[SPMS1_SYSEX_NAME_HEADER + SPMS1_PATCH_NAME_SIZE + 1];
uint8_t g_spms1_uart_dump_size = 0;
uint8_t g_spms1_uart_dump_sent = 0;
#endif  // defined(SPMS1_USE_UART_MIDI)

void spms1SendControlChange(uint8_t number, uint8_t value) {
#if defined(SPMS1_USE_USB_MIDI)
  if (g_spms1_dump_ports & 1) {
    USB_MIDI.sendControlChange(number, value, g_spms1_dump_ch + 1);
  }
#endif  // defined(SPMS1_USE_USB_MIDI)
#if defined(SPMS1_USE_UART_MIDI)
  if (g_spms1_dump_ports & 2) {
    g_spms1_uart_dump[g_spms1_uart_dump_size++] = (uint8_t)(0xB0 | g_spms1_dump_ch);
    g_spms1_uart_dump[g_spms1_uart_dump_size++] = number;
    g_spms1_uart_dump[g_spms1_uart_dump_size++] = value;
  }
#endif  // defined(SPMS1_USE_UART_MIDI)
}

void spms1ProcessDump() {
  static int32_t s_part = 0;
  static uint8_t s_msb = 0xFF;
  static uint8_t s_order[SPMS1_RUN_ORDER_SIZE];
  static uint8_t s_ccs_sent[128 / 8];
#if defined(SPMS1_USE_UART_MIDI)
  while (g_spms1_uart_dump_sent < g_spms1_uart_dump_size && SPMS1_UART_MIDI_SERIAL.availableForWrite() > 0) {
    SPMS1_UART_MIDI_SERIAL.write(g_spms1_uart_dump[g_spms1_uart_dump_sent++]);
  }
  if (g_spms1_uart_dump_sent < g_spms1_uart_dump_size) {
    return;
  }
  g_spms1_uart_dump_size = 0;
  g_spms1_uart_dump_sent = 0;
#endif  // defined(SPMS1_USE_UART_MIDI)
  if (g_spms1_dump_ports == 0) {
    return;
  }
  const uint8_t ch = g_spms1_dump_ch;

  if (s_part == 0) {
    // The run order slots never written (0) first, and then the others in the order they were written
    uint32_t n = 0;
    for (int32_t slot = 0; slot < SPMS1_RUN_ORDER_SIZE; ++slot) {
      if (g_midi_run_order_written[ch][slot] == 0) {
        s_order[n++] = (uint8_t)slot;
      }
    }
    uint32_t last = 0;
    while (n < SPMS1_RUN_ORDER_SIZE) {
      uint32_t next = UINT32_MAX;
      int32_t next_slot = -1;
      for (int32_t slot = 0; slot < SPMS1_RUN_ORDER_SIZE; ++slot) {
        uint32_t written = g_midi_run_order_written[ch][slot];
        if (written > last && written < next) {
          next = written;
          next_slot = slot;
        }
      }
      if (next_slot < 0) {
        break;
      }
      s_order[n++] = (uint8_t)next_slot;
      last = next;
    }
    s_msb = 0xFF;
    for (uint32_t i = 0; i < sizeof(s_ccs_sent); ++i) {
      s_ccs_sent[i] = 0;
    }
  }

  if (s_part < SPMS1_DUMP_ENTRIES) {
    int32_t nrpn = (s_part < SPMS1_DUMP_RUN_ORDER) ? s_order[s_part] : g_spms1_patch_entries[s_part - SPMS1_DUMP_RUN_ORDER];
    uint8_t msb = (uint8_t)(SPMS1_NRPN_MSB_BASE + (nrpn >> 7));
    if (msb != s_msb) {
      spms1SendControlChange(99, msb);
      s_msb = msb;
    }
    spms1SendControlChange(98, (uint8_t)(nrpn & 0x7F));
    spms1SendControlChange(6, g_midi_nrpn_values[ch][nrpn]);
    ++s_part;
    return;
  }

  // The CCs of the controls (category 3), each once, but those of the NRPN and the Channel Mode
  while (s_part < SPMS1_DUMP_CCS) {
    int32_t i = s_part - SPMS1_DUMP_ENTRIES;
    ++s_part;
    if (i >= 128) {
      break;
    }
    uint8_t cc = g_midi_nrpn_values[ch][384 + i];
    if (cc == 0 || cc >= 120 || cc == 6 || cc == 38 || cc == 98 || cc == 99 || cc == 100 || cc == 101 ||
        (s_ccs_sent[cc >> 3] & (1 << (cc & 7)))) {
      continue;
    }
    s_ccs_sent[cc >> 3] |= (uint8_t)(1 << (cc & 7));
    spms1SendControlChange(cc, g_midi_cc_values[ch][cc]);
    return;
  }

  // The name, as the SysEx of command 02 (see spms1_midi_state.h)
  uint8_t sysex[SPMS1_SYSEX_NAME_HEADER + SPMS1_PATCH_NAME_SIZE + 1] = {
    0xF0, 0x7D, 0x53, 0x31, ch, SPMS1_SYSEX_CMD_NAME,
    (uint8_t)(SPMS1_PATCH_SPEC_HASH & 0x7F), (uint8_t)((SPMS1_PATCH_SPEC_HASH >> 7) & 0x7F),
    (uint8_t)((SPMS1_PATCH_SPEC_HASH >> 14) & 0x7F), (uint8_t)((SPMS1_PATCH_SPEC_HASH >> 21) & 0x7F),
    (uint8_t)((SPMS1_PATCH_SPEC_HASH >> 28) & 0x7F),
  };
  uint32_t size = SPMS1_SYSEX_NAME_HEADER;
  for (uint32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
    uint8_t c = g_spms1_patch_name[ch][i];
    if (c < 0x20 || c > 0x7E) {
      break;
    }
    sysex[size++] = c;
  }
  sysex[size++] = 0xF7;
#if defined(SPMS1_USE_USB_MIDI)
  if (g_spms1_dump_ports & 1) {
    USB_MIDI.sendSysEx(size, sysex, true);
  }
#endif  // defined(SPMS1_USE_USB_MIDI)
#if defined(SPMS1_USE_UART_MIDI)
  if (g_spms1_dump_ports & 2) {
    memcpy(g_spms1_uart_dump, sysex, size);
    g_spms1_uart_dump_size = (uint8_t)size;
  }
#endif  // defined(SPMS1_USE_UART_MIDI)

  s_part = 0;
  g_spms1_dump_ports = 0;
}

void setup1() {
  // The synth runs on this core, with flush-to-zero: a denormal result is 0.0, so a smoothing stage
  // or a decaying state heading for 0.0 lands on it rather than sinking into the denormals (see
  // Dsp.smooth in spms1_dsp.rb). FPSCR is per core, so it is set here, ahead of Spms1_main.
  uint32_t fpscr;
  __asm volatile("vmrs %0, fpscr" : "=r"(fpscr));
  fpscr |= (1u << 24);  // FZ
  __asm volatile("vmsr fpscr, %0" : : "r"(fpscr));

  // Where two of the cores and the DMA reach for one bank of SRAM in the same cycle, this core goes
  // first, so what core 0 does (the MIDI handlers in Ruby) does not hold the synth up; core 0 and the DMA wait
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
}

// A Ruby raise out of the synth, its class name and message, for Debug Print; core 1 stops there.
const char* volatile g_spms1_raise_class = NULL;
const char* volatile g_spms1_raise_message = NULL;

void loop1() {
  // A buffer, and back: write_to_audio_buffer waits while the output is full.
  const char* cls;
  const char* msg;
  if (spms1_process_buffer(&cls, &msg)) {
    g_spms1_raise_message = msg;
    g_spms1_raise_class = cls;
    for (;;) {
      tight_loop_contents();
    }
  }
}

void setup() {
  delay(100);

#if defined(SPMS1_USE_DEBUG_PRINT) && !defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
  pinMode(SPMS1_DEBUG_PRINT_RX_PIN, INPUT_PULLUP);
  SPMS1_DEBUG_PRINT_SERIAL.setTX(SPMS1_DEBUG_PRINT_TX_PIN);
  SPMS1_DEBUG_PRINT_SERIAL.setRX(SPMS1_DEBUG_PRINT_RX_PIN);
  SPMS1_DEBUG_PRINT_SERIAL.begin(115200);
#endif  // defined(SPMS1_USE_DEBUG_PRINT) && !defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)

#if defined(SPMS1_USE_USB_MIDI)
  TinyUSB_Device_Init(0);
#if defined(SPMS1_USE_DEBUG_PRINT) && defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
  TinyUSBDevice.addInterface(Serial);  // TinyUSB_Device_Init() clears the configuration, Serial included
#endif  // defined(SPMS1_USE_DEBUG_PRINT) && defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
  USBDevice.setManufacturerDescriptor("ISGK Instruments");
  USBDevice.setProductDescriptor("SPMS-1 (type-2)");
  USB_MIDI.setHandleNoteOn(handleNoteOn);
  USB_MIDI.setHandleNoteOff(handleNoteOff);
  USB_MIDI.setHandleControlChange(handleControlChange);
  USB_MIDI.setHandleProgramChange(handleProgramChange);
  USB_MIDI.setHandlePitchBend(handlePitchBend);
  USB_MIDI.setHandleSystemExclusive(handleSystemExclusive);
  USB_MIDI.begin(MIDI_CHANNEL_OMNI);
  USB_MIDI.turnThruOff();
#endif  // defined(SPMS1_USE_USB_MIDI)

#if defined(SPMS1_USE_UART_MIDI)
  UART_MIDI.setHandleNoteOn(handleNoteOn);
  UART_MIDI.setHandleNoteOff(handleNoteOff);
  UART_MIDI.setHandleControlChange(handleControlChange);
  UART_MIDI.setHandleProgramChange(handleProgramChange);
  UART_MIDI.setHandlePitchBend(handlePitchBend);
  UART_MIDI.setHandleSystemExclusive(handleSystemExclusive);
  UART_MIDI.begin(MIDI_CHANNEL_OMNI);  // Begins the serial too, and only once: SerialPIO cannot take a second begin
  UART_MIDI.turnThruOff();
  gpio_pull_up(SPMS1_UART_MIDI_RX_PIN);  // After the begin, which leaves the RX pin without pulls
#endif  // defined(SPMS1_USE_UART_MIDI)

  // The handlers' VM, before the first message.
  spms1_control_init();

#if defined(ARDUINO_RASPBERRY_PI_PICO) || defined(ARDUINO_RASPBERRY_PI_PICO_2)
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);

  pinMode(23, OUTPUT);  // RT6150 (PMIC) Power Save Pin
  digitalWrite(23, HIGH);
#endif  // defined(ARDUINO_RASPBERRY_PI_PICO) || defined(ARDUINO_RASPBERRY_PI_PICO_2)
}

void loop() {
#if defined(SPMS1_USE_USB_MIDI)
  // 1 byte per read(), as UART_MIDI below: 4 bytes per loop (1 ms or a little more) keep up with
  // what 31250 bps brings, about 3.2 bytes, so USB MIDI is at least as fast as the UART
  mutex_enter_blocking(&__usb_mutex);
  g_spms1_midi_rx_port = 1;
  for (uint32_t i = 0; i < 4; i++) {
    USB_MIDI.read();
  }
  mutex_exit(&__usb_mutex);
#endif  // defined(SPMS1_USE_USB_MIDI)

#if defined(SPMS1_USE_UART_MIDI)
  // The MIDI Library parses 1 byte per read(), and up to about 3.2 bytes arrive per loop (1 ms or
  // a little more) at 31250 bps, so read 8 bytes per loop not to overflow the receive FIFO
  g_spms1_midi_rx_port = 2;
  for (uint32_t i = 0; i < 8; i++) {
    UART_MIDI.read();
  }
#endif  // defined(SPMS1_USE_UART_MIDI)
  g_spms1_midi_rx_port = 0;

  // A Dump asked (see spms1ProcessDump), a part a loop
#if defined(SPMS1_USE_USB_MIDI)
  mutex_enter_blocking(&__usb_mutex);
#endif  // defined(SPMS1_USE_USB_MIDI)
  spms1ProcessDump();
#if defined(SPMS1_USE_USB_MIDI)
  mutex_exit(&__usb_mutex);
#endif  // defined(SPMS1_USE_USB_MIDI)

#if defined(SPMS1_USE_DEBUG_PRINT)
  static uint8_t s_loop_counter = 0;
  if (++s_loop_counter == 0) {
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[1;1H\e[K");
    SPMS1_DEBUG_PRINT_SERIAL.print("min ");
    SPMS1_DEBUG_PRINT_SERIAL.print(g_debug_measurement_min_us);
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[2;1H\e[K");
    SPMS1_DEBUG_PRINT_SERIAL.print("max ");
    SPMS1_DEBUG_PRINT_SERIAL.print(g_debug_measurement_max_us);

    // Sampled rather than a true high-water mark: tracking the peak would mean a compare and a
    // store inside _sp_gc_root_push, which the module process methods sit on. The count is stable
    // once the synth is running, so sampling it from here is enough to size sp_gc_roots.
    static int s_gc_nroots_max = 0;
    if (sp_gc_nroots > s_gc_nroots_max) { s_gc_nroots_max = sp_gc_nroots; }
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[3;1H\e[K");
    SPMS1_DEBUG_PRINT_SERIAL.print("gc roots ");
    SPMS1_DEBUG_PRINT_SERIAL.print(sp_gc_nroots);
    SPMS1_DEBUG_PRINT_SERIAL.print(" peak ");
    SPMS1_DEBUG_PRINT_SERIAL.print(s_gc_nroots_max);
    // The longest a message took the handlers in Ruby (core 0) since the last report, and 1-3
    // if their VM stopped (see spms1_control.c).
    SPMS1_DEBUG_PRINT_SERIAL.print("  midi max ");
    SPMS1_DEBUG_PRINT_SERIAL.print(g_spms1_control_max_us);
    SPMS1_DEBUG_PRINT_SERIAL.print(" failed ");
    SPMS1_DEBUG_PRINT_SERIAL.print(g_spms1_control_failed);
    g_spms1_control_max_us = 0;
    SPMS1_DEBUG_PRINT_SERIAL.println();

    // The output's DMA passing the writer, since the start: a click each, while anything sounds.
    // The writes to the output come after the span min and max measure, so they show up here first.
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[4;1H\e[K");
    SPMS1_DEBUG_PRINT_SERIAL.print("underruns ");
#if defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
    SPMS1_DEBUG_PRINT_SERIAL.print(g_pwm_output.getUnderruns());
#else  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
    SPMS1_DEBUG_PRINT_SERIAL.print(g_i2s_output.getUnderruns());
#endif  // defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
    SPMS1_DEBUG_PRINT_SERIAL.println();

    // The name of the patch the synth has (channel 1, as the synth plays), and that of one of the
    // programs #0-7 kept, a program a report in turn (all of them in 8 reports, about 2 s), "---" for
    // one not kept or not readable by this sketch (the magic, the layout and the spec hash, not the
    // hash of the payload, read from the flash): the same bytes each report (the names padded to 32
    // characters), so that a report costs core 0 the same whatever changed; core 1 is not touched.
    char patch_line[] = "\e[5;1H\e[K\e[6;1H\e[Kpatch " "                                ";  // a blank line before it
    const uint32_t patch_name_at = sizeof(patch_line) - 1 - SPMS1_PATCH_NAME_SIZE;
    for (uint32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
      uint8_t c = g_spms1_patch_name[0][i];
      patch_line[patch_name_at + i] = (c >= 0x20 && c <= 0x7E) ? (char)c : ' ';
    }
    SPMS1_DEBUG_PRINT_SERIAL.print(patch_line);
    SPMS1_DEBUG_PRINT_SERIAL.println();

    static uint8_t s_shown_program = 0;
    s_shown_program = (s_shown_program + 1) & (SPMS1_PROGRAMS - 1);
    char program_line[] = "\e[07;1H\e[K#0 " "                                ";  // the row in two digits, 07-14
    const uint32_t program_name_at = sizeof(program_line) - 1 - SPMS1_PATCH_NAME_SIZE;
    program_line[2] = (char)('0' + (7 + s_shown_program) / 10);
    program_line[3] = (char)('0' + (7 + s_shown_program) % 10);
    program_line[program_name_at - 2] = (char)('0' + s_shown_program);
    const uint8_t* image = spms1_storage_data(s_shown_program);
    uint32_t readable = image && image[0] == 'S' && image[1] == 'P' && image[2] == 'M' && image[3] == '2' &&
                        image[4] == SPMS1_PATCH_IMAGE_VERSION && spms1_get_u32(image + 16) == SPMS1_PATCH_SPEC_HASH;
    const uint8_t* name = image ? image + SPMS1_PATCH_IMAGE_HEADER + SPMS1_NRPN_SIZE + 128 + SPMS1_RUN_ORDER_SIZE : NULL;
    for (uint32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
      uint8_t c = readable ? name[i] : (uint8_t)((i < 3) ? '-' : ' ');
      program_line[program_name_at + i] = (c >= 0x20 && c <= 0x7E) ? (char)c : ' ';
    }
    SPMS1_DEBUG_PRINT_SERIAL.print(program_line);
    SPMS1_DEBUG_PRINT_SERIAL.println();
#if defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
#if defined(SPMS1_USE_USB_MIDI)
    mutex_enter_blocking(&__usb_mutex);
#endif  // defined(SPMS1_USE_USB_MIDI)
    g_debug_print_buffer.transfer_to(Serial);
#if defined(SPMS1_USE_USB_MIDI)
    mutex_exit(&__usb_mutex);
#endif  // defined(SPMS1_USE_USB_MIDI)
#endif  // defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
    // Both cleared on every report, so the pair brackets the buffers since the last one rather
    // than since boot. min is the uncontended compute time, max is what the deadline is about,
    // and the gap between them is interference from core0 and interrupts.
    g_debug_measurement_min_us = UINT32_MAX;
    g_debug_measurement_max_us = 0;
  }
#endif  // defined(SPMS1_USE_DEBUG_PRINT)

  delay(1);
}

void handleNoteOn(byte channel, byte pitch, byte velocity)
{
  spms1_handle_note_on(channel - 1, pitch, velocity);
}

void handleNoteOff(byte channel, byte pitch, byte velocity)
{
  spms1_handle_note_off(channel - 1, pitch);
}

void handleControlChange(byte channel, byte number, byte value)
{
  spms1_handle_control_change(channel - 1, number, value);
}

void handleProgramChange(byte channel, byte number)
{
  spms1_handle_program_change(channel - 1, number);
}

void handlePitchBend(byte channel, int bend)
{
  spms1_handle_pitch_bend(channel - 1, bend);
}

// The whole message, F0 and F7 included. One longer than the library takes comes in parts, which
// spms1_handle_sysex ignores, as none ends in F7 with the header before it.
void handleSystemExclusive(byte* array, unsigned size)
{
  spms1_handle_sysex(array, size);
}
