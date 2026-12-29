/*
 * MIDI Synthesizer SPMS-1 (type-2): the program on core 0, which passes MIDI on to the synth
 *
 * The synth, on core 1, is spms1_synth.cpp, and all this sketch knows of it is its API,
 * spms1_synth.h, where PWM audio is chosen in place of I2S as well.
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
#define SPMS1_USE_SCRIPT                    // Runs a script in Ruby that the editor sends ("Send to Device" of the Script tab); comment out for C++ alone (see loop())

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
#define SPMS1_I2S_DAC_MUTE_OFF_PIN          (22)  // -1 if GP22 is used for something else
#define SPMS1_I2S_DATA_PIN                  (9)
#define SPMS1_I2S_BCLK_PIN                  (10)  // LRCLK is SPMS1_I2S_BCLK_PIN + 1

// PWM audio: for Pimoroni Pico VGA Demo Base (PIM553)
#define SPMS1_PWM_AUDIO_L_PIN               (28)
#define SPMS1_PWM_AUDIO_R_PIN               (27)

////////////////////////////////////////////////////////////////

#include "spms1_synth.h"

#if defined(SPMS1_USE_SCRIPT)
#include "spms1_script_vm.h"
#if defined(SPMS1_SCRIPT)
#include "spms1_script.h"
#endif  // defined(SPMS1_SCRIPT)
static uint32_t g_script_max_us = 0;  // the longest call since the last report
#endif  // defined(SPMS1_USE_SCRIPT)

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
#endif  // defined(SPMS1_USE_USB_MIDI)

#if defined(SPMS1_USE_UART_MIDI)
// UART MIDI, which a script can start on other pins, or do without
class SPMS1_UartMidi {
  SerialPIO* m_serial = nullptr;
  int        m_tx_pin = -1;
  int        m_rx_pin = -1;

public:
  void begin(int tx_pin, int rx_pin, int speed) {
    end();
    m_tx_pin = tx_pin;
    m_rx_pin = rx_pin;
    m_serial = new SerialPIO(tx_pin, rx_pin, 256);  // FIFO: 256 bytes, to absorb bursts
    m_serial->begin(speed);
    gpio_pull_up(rx_pin);  // After the begin, which leaves the RX pin without pulls
  }

  void end() {
    if (!m_serial) { return; }
    m_serial->flush();
    delete m_serial;
    m_serial = nullptr;
    for (int pin : {m_tx_pin, m_rx_pin}) {
      gpio_deinit(pin);
      gpio_pull_up(pin);  // The line stays idle, should it be started again
    }
  }

  int available() { return m_serial ? m_serial->available() : 0; }
  int read() { return m_serial ? m_serial->read() : -1; }
  int availableForWrite() { return m_serial ? m_serial->availableForWrite() : 0; }
  size_t write(uint8_t c) { return m_serial ? m_serial->write(c) : 0; }
};
SPMS1_UartMidi g_uart_midi_serial;
#endif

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

// The MIDI between a port of this board and the port of the synth that stands for it: the bytes in,
// and those the synth sends back (a Dump), a few messages at a time, as there is room for them. What
// does not fit yet waits where it is: in TinyUSB (so that the USB host waits too), in the UART's FIFO, or
// here.
template <typename T, uint8_t PORT>
class SPMS1_MidiPort {
  T&       m_serial;
  uint8_t  m_out[SPMS1_MIDI_READ_SIZE];
  uint32_t m_out_size = 0;
  uint32_t m_out_sent = 0;

public:
  SPMS1_MidiPort(T& serial) : m_serial(serial) {}

  void transfer_in() {
    while (spms1_midi_writable(PORT) >= 3 && m_serial.available() > 0) {
#if defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
      if (!spms1_script_midi_has_room(PORT)) { return; }
      uint8_t b = (uint8_t)m_serial.read();
      spms1_script_loader_write(PORT, b);
      spms1_script_midi_write(PORT, b);
#else  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
      uint8_t b = (uint8_t)m_serial.read();
      spms1_midi_write(PORT, &b, 1);
#endif  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
    }
  }

  template <typename ROOM>
  void transfer_out(ROOM has_room) {
    if (m_out_sent == m_out_size) {
      m_out_size = spms1_midi_read(PORT, m_out, sizeof(m_out));
#if defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
      if (m_out_size == 0) { m_out_size = spms1_script_loader_read(PORT, m_out, sizeof(m_out)); }
#endif  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
#if defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
      if (PORT == SPMS1_MIDI_PORT_UART && m_out_size == 0) {
        for (int b; m_out_size < sizeof(m_out) && (b = spms1_script_uart_out()) >= 0; ) { m_out[m_out_size++] = (uint8_t)b; }
      }
#endif  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
      m_out_sent = 0;
    }
    while (m_out_sent < m_out_size && has_room() && m_serial.write(m_out[m_out_sent]) == 1) {
      ++m_out_sent;
    }
  }
};

#if defined(SPMS1_USE_USB_MIDI)
SPMS1_MidiPort<Adafruit_USBD_MIDI, SPMS1_MIDI_PORT_USB> g_usb_midi_port(usbd_midi);
#endif  // defined(SPMS1_USE_USB_MIDI)
#if defined(SPMS1_USE_UART_MIDI)
SPMS1_MidiPort<SPMS1_UartMidi, SPMS1_MIDI_PORT_UART> g_uart_midi_port(SPMS1_UART_MIDI_SERIAL);
#endif  // defined(SPMS1_USE_UART_MIDI)

#if defined(SPMS1_USE_DEBUG_PRINT)
// Not in the API (spms1_synth.cpp): 32 characters
extern "C" void spms1_get_patch_name(int32_t program, char* name);
#endif  // defined(SPMS1_USE_DEBUG_PRINT)

void setup() {
  delay(100);

  // First, as it may set the system clock, which the UART's speed comes from
  const spms1_config_t config = {SPMS1_I2S_DATA_PIN, SPMS1_I2S_BCLK_PIN, SPMS1_I2S_DAC_MUTE_OFF_PIN,
                                 SPMS1_PWM_AUDIO_L_PIN, SPMS1_PWM_AUDIO_R_PIN, SPMS1_KEEP_SYSTEM_CLOCK, SPMS1_PWM_AUDIO_DEFAULT};
#if defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
  spms1_script_audio_default(&config);  // Started by SPMS1.new of the script, or without a script, by loop() with this
#else  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
  spms1_start(&config);
#endif  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)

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
  usbd_midi.begin();
#endif  // defined(SPMS1_USE_USB_MIDI)

#if defined(SPMS1_USE_UART_MIDI)
#if defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
  static_assert(SPMS1_UART_MIDI_SPEED == SPMS1_SCRIPT_UART_SPEED, "a script takes it for that of MIDI");
  // Started by SPMS1::MIDIIn.new or UART.new of the script, or without a script, by loop() on these pins
  spms1_script_uart_midi(SPMS1_UART_MIDI_TX_PIN, SPMS1_UART_MIDI_RX_PIN, [](int tx_pin, int rx_pin, int speed) {
    if (tx_pin >= 0) { SPMS1_UART_MIDI_SERIAL.begin(tx_pin, rx_pin, speed); } else { SPMS1_UART_MIDI_SERIAL.end(); }
  });
#else  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
  SPMS1_UART_MIDI_SERIAL.begin(SPMS1_UART_MIDI_TX_PIN, SPMS1_UART_MIDI_RX_PIN, SPMS1_UART_MIDI_SPEED);
#endif  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
#endif  // defined(SPMS1_USE_UART_MIDI)

#if defined(ARDUINO_RASPBERRY_PI_PICO) || defined(ARDUINO_RASPBERRY_PI_PICO_2)
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);

  pinMode(23, OUTPUT);  // RT6150 (PMIC) Power Save Pin
  digitalWrite(23, HIGH);
#endif  // defined(ARDUINO_RASPBERRY_PI_PICO) || defined(ARDUINO_RASPBERRY_PI_PICO_2)

#if defined(SPMS1_USE_SCRIPT)
  spms1_script_init();
#endif  // defined(SPMS1_USE_SCRIPT)
}

void loop() {
  spms1_task();  // Writes a Save to the flash

#if defined(SPMS1_USE_USB_MIDI)
  mutex_enter_blocking(&__usb_mutex);
  g_usb_midi_port.transfer_in();
  g_usb_midi_port.transfer_out([] { return true; });
  mutex_exit(&__usb_mutex);
#endif  // defined(SPMS1_USE_USB_MIDI)

#if defined(SPMS1_USE_UART_MIDI)
  g_uart_midi_port.transfer_in();
  g_uart_midi_port.transfer_out([] { return SPMS1_UART_MIDI_SERIAL.availableForWrite() > 0; });
#endif  // defined(SPMS1_USE_UART_MIDI)

  // A program of yours in C++ goes here: it plays the synth by spms1_midi_write(SPMS1_MIDI_PORT_SCRIPT, ...) (spms1_synth.h), and must
  // not wait. To change the MIDI on its way to the synth, see SPMS1_MidiPort::transfer_in() above.

#if defined(SPMS1_USE_SCRIPT)
  uint32_t script_start_us = micros();
  spms1_script_run(script_start_us);
#if defined(SPMS1_SCRIPT)
  spms1_script_ports_run();
#endif  // defined(SPMS1_SCRIPT)
  uint32_t script_us = micros() - script_start_us;
  if (script_us > g_script_max_us) { g_script_max_us = script_us; }
#endif  // defined(SPMS1_USE_SCRIPT)

#if defined(SPMS1_USE_DEBUG_PRINT)
  static uint8_t s_loop_counter = 0;
  if (++s_loop_counter == 0) {
    spms1_status_t status;
    spms1_get_status(&status);
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[1;1H\e[K");
    SPMS1_DEBUG_PRINT_SERIAL.print("min ");
    SPMS1_DEBUG_PRINT_SERIAL.print(status.min_us);
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[2;1H\e[K");
    SPMS1_DEBUG_PRINT_SERIAL.print("max ");
    SPMS1_DEBUG_PRINT_SERIAL.print(status.max_us);

    // Sampled rather than a true high-water mark: tracking the peak would mean a compare and a
    // store inside _sp_gc_root_push, which the module process methods sit on. The count is stable
    // once the synth is running, so sampling it from here is enough to size sp_gc_roots.
    static int s_gc_nroots_max = 0;
    if (status.gc_roots > s_gc_nroots_max) { s_gc_nroots_max = status.gc_roots; }
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[3;1H\e[K");
    SPMS1_DEBUG_PRINT_SERIAL.print("gc roots ");
    SPMS1_DEBUG_PRINT_SERIAL.print(status.gc_roots);
    SPMS1_DEBUG_PRINT_SERIAL.print(" peak ");
    SPMS1_DEBUG_PRINT_SERIAL.print(s_gc_nroots_max);
    // The most bytes of MIDI waiting for core 1 since the last report, on one port.
    SPMS1_DEBUG_PRINT_SERIAL.print("  midi queue ");
    SPMS1_DEBUG_PRINT_SERIAL.print(status.midi_waiting_max);
    SPMS1_DEBUG_PRINT_SERIAL.println();

    // The output's DMA passing the writer, since the start: a click each, while anything sounds.
    // The writes to the output come after the span min and max measure, so they show up here first.
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[4;1H\e[K");
    SPMS1_DEBUG_PRINT_SERIAL.print("underruns ");
    SPMS1_DEBUG_PRINT_SERIAL.print(status.underruns);
    SPMS1_DEBUG_PRINT_SERIAL.print("  clock ");
    SPMS1_DEBUG_PRINT_SERIAL.print(status.system_clock_khz);
#if defined(SPMS1_USE_SCRIPT)
    // 0 while it runs (see g_spms1_script_stopped), and its longest call, in us
    SPMS1_DEBUG_PRINT_SERIAL.print("  script ");
    SPMS1_DEBUG_PRINT_SERIAL.print(g_spms1_script_stopped);
    SPMS1_DEBUG_PRINT_SERIAL.print(" ");
    SPMS1_DEBUG_PRINT_SERIAL.print(g_script_max_us);
    g_script_max_us = 0;
#endif  // defined(SPMS1_USE_SCRIPT)
    SPMS1_DEBUG_PRINT_SERIAL.println();

    // The name of the patch the synth has (channel 1, as the synth plays), and that of one of the
    // programs #0-7 kept, a program a report in turn (all of them in 8 reports, about 2 s), "---" for
    // one not kept or not readable by this sketch (the magic, the layout and the spec hash, not the
    // hash of the payload, read from the flash): the same bytes each report (the names padded to 32
    // characters), so that a report costs core 0 the same whatever changed; core 1 is not touched.
    char patch_line[] = "\e[5;1H\e[K\e[6;1H\e[Kpatch " "                                ";  // a blank line before it
    spms1_get_patch_name(-1, &patch_line[sizeof(patch_line) - 1 - 32]);
    SPMS1_DEBUG_PRINT_SERIAL.print(patch_line);
    SPMS1_DEBUG_PRINT_SERIAL.println();

    static uint8_t s_shown_program = 0;
    s_shown_program = (s_shown_program + 1) & 7;
    char program_line[] = "\e[07;1H\e[K#0 " "                                ";  // the row in two digits, 07-14
    const uint32_t program_name_at = sizeof(program_line) - 1 - 32;
    program_line[2] = (char)('0' + (7 + s_shown_program) / 10);
    program_line[3] = (char)('0' + (7 + s_shown_program) % 10);
    program_line[program_name_at - 2] = (char)('0' + s_shown_program);
    spms1_get_patch_name(s_shown_program, &program_line[program_name_at]);
    SPMS1_DEBUG_PRINT_SERIAL.print(program_line);
    SPMS1_DEBUG_PRINT_SERIAL.println();

#if defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
    SPMS1_DEBUG_PRINT_SERIAL.print("\e[16;1H\e[K> ");
    SPMS1_DEBUG_PRINT_SERIAL.print(spms1_script_last_line());
    SPMS1_DEBUG_PRINT_SERIAL.println();
#endif  // defined(SPMS1_USE_SCRIPT) && defined(SPMS1_SCRIPT)
#if defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
#if defined(SPMS1_USE_USB_MIDI)
    mutex_enter_blocking(&__usb_mutex);
#endif  // defined(SPMS1_USE_USB_MIDI)
    g_debug_print_buffer.transfer_to(Serial);
#if defined(SPMS1_USE_USB_MIDI)
    mutex_exit(&__usb_mutex);
#endif  // defined(SPMS1_USE_USB_MIDI)
#endif  // defined(SPMS1_DEBUG_PRINT_USE_USB_SERIAL)
  }
#endif  // defined(SPMS1_USE_DEBUG_PRINT)

  delay(1);
}
