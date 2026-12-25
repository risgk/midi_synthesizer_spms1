/*
 * MIDI Synthesizer SPMS-1 (type-2) PC simulator
 *
 * Runs spms1_main.c, the Spinel output the sketch runs, on Windows, macOS or Linux. This file
 * stands in for spms1.ino: the MIDI tables and handlers are the sketch's, audio goes out
 * through PortAudio, loaded at run time, and MIDI comes in through WinMM, CoreMIDI, or the ALSA raw
 * MIDI devices (/dev/snd/midiC*D*).
 *
 *   spms1_sim [--list] [--midi-in N|NAME] [--sequencer] [--frames N] [--host wasapi|mme|ds|alsa|jack|default]
 */
#include <stdbool.h>
#include <stdint.h>
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#include <xmmintrin.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#include <mmsystem.h>
#elif defined(__APPLE__)
#include <dlfcn.h>
#include <time.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <glob.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#endif


// The device runs the synth with flush-to-zero (FPSCR.FZ, see setup1 in spms1.ino), which makes a
// denormal result or operand 0.0; the host is set to do the same, so that a render matches it and
// a smoothing stage heading for 0.0 lands on it here too (see Dsp.smooth in spms1_dsp.rb).
static void spms1_flush_to_zero(void) {
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
  _mm_setcsr(_mm_getcsr() | 0x8040);  // FTZ and DAZ
#elif defined(__aarch64__)
  uint64_t fpcr;
  __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
  fpcr |= (1ull << 24);  // FZ
  __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
#endif
}


/* ---- MIDI state, the sketch's own ---- */

#define SPMS1_MIDI_QUEUE
#define SPMS1_MIDI_QUEUE_SIZE (65536)
#include "spms1_midi_state.h"
/* Spms1_main and Spms1.process_buffer, Spinel's output, as the sketch runs them. */
#include "spms1_run.h"
/* The sequencer in Ruby, run by mruby/c: one more MIDI input, by the clock of the audio written. */
#include "spms1_sequencer.h"
static int g_sequencer;
static int sequencer_write(const uint8_t *data, uint32_t size) {
  if (spms1_midi_writable(SPMS1_MIDI_PORT_SEQUENCER) < size) return 0;
  for (uint32_t i = 0; i < size; i++) spms1_midi_write(SPMS1_MIDI_PORT_SEQUENCER, data[i]);
  return 1;
}
static void run_sequencer(double frames, double sample_rate) {
  static int reported;
  if (!g_sequencer) return;
  spms1_sequencer_run((uint32_t)(uint64_t)(frames * 1e6 / sample_rate));
  if (g_spms1_sequencer_stopped > 1 && !reported) {
    reported = 1;
    fprintf(stderr, "The sequencer stopped (%d)\n", (int)g_spms1_sequencer_stopped);
  }
}

/* ---- MIDI input ---- */

#if defined(_WIN32)

static HMIDIIN g_midi_in;

static int midi_in_count(void) { return (int)midiInGetNumDevs(); }

static void midi_in_name(int i, char *buf, size_t size) {
  MIDIINCAPSA caps;
  if (midiInGetDevCapsA((UINT)i, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
    snprintf(buf, size, "%s", caps.szPname);
  } else {
    snprintf(buf, size, "?");
  }
}

/* WinMM delivers each short message whole, with running status already resolved. */
static void CALLBACK midi_in_proc(HMIDIIN h, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR p2) {
  (void)h; (void)inst; (void)p2;
  if (msg == MIM_DATA) {
    uint8_t status = (uint8_t)(p1 & 0xFF);
    if (status < 0xF0) {
      spms1_midi_write(0, status);
      spms1_midi_write(0, (uint8_t)((p1 >> 8) & 0x7F));
      if ((status & 0xE0) != 0xC0) spms1_midi_write(0, (uint8_t)((p1 >> 16) & 0x7F));
    }
  }
}

static int midi_in_open(int i) {
  if (midiInOpen(&g_midi_in, (UINT)i, (DWORD_PTR)midi_in_proc, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
    return 0;
  }
  midiInStart(g_midi_in);
  return 1;
}

#elif defined(__APPLE__)

static MIDIClientRef g_midi_client;
static MIDIPortRef g_midi_port;

static int midi_in_count(void) { return (int)MIDIGetNumberOfSources(); }

static void midi_in_name(int i, char *buf, size_t size) {
  CFStringRef name = NULL;
  snprintf(buf, size, "?");
  if (MIDIObjectGetStringProperty(MIDIGetSource((ItemCount)i), kMIDIPropertyDisplayName, &name) == noErr && name) {
    CFStringGetCString(name, buf, (CFIndex)size, kCFStringEncodingUTF8);
    CFRelease(name);
  }
}

/* CoreMIDI hands over a byte stream, which goes to the synth as it comes. */
static void midi_read_proc(const MIDIPacketList *list, void *ref, void *src) {
  (void)ref; (void)src;
  const MIDIPacket *p = &list->packet[0];
  for (UInt32 i = 0; i < list->numPackets; i++) {
    for (UInt16 j = 0; j < p->length; j++) spms1_midi_write(0, p->data[j]);
    p = MIDIPacketNext(p);
  }
}

static int midi_in_open(int i) {
  if (MIDIClientCreate(CFSTR("SPMS-1 (type-2) simulator"), NULL, NULL, &g_midi_client) != noErr) return 0;
  if (MIDIInputPortCreate(g_midi_client, CFSTR("MIDI In"), midi_read_proc, NULL, &g_midi_port) != noErr) return 0;
  return MIDIPortConnectSource(g_midi_port, MIDIGetSource((ItemCount)i), NULL) == noErr;
}

#else

/* The ALSA raw MIDI devices, one file for each port of each card: what a USB MIDI keyboard or
   interface shows up as, with no library needed. Software ports of the ALSA sequencer (a virtual
   keyboard, for one) have no such file; `aconnect` cannot route them here. */
static glob_t g_midi_devices;
static int g_midi_devices_found;

static int midi_in_count(void) {
  if (!g_midi_devices_found) {
    g_midi_devices_found = 1;
    if (glob("/dev/snd/midiC*D*", 0, NULL, &g_midi_devices) != 0) g_midi_devices.gl_pathc = 0;
  }
  return (int)g_midi_devices.gl_pathc;
}

/* The card's name from /proc/asound/cards ("  1 [Keyboard       ]: USB-Audio - The Name"), and the
   device file, since one card may have several ports. */
static void midi_in_name(int i, char *buf, size_t size) {
  const char *path = g_midi_devices.gl_pathv[i];
  int card = -1, device = -1;
  char line[256], card_name[200] = "";
  sscanf(path, "/dev/snd/midiC%dD%d", &card, &device);
  FILE *f = fopen("/proc/asound/cards", "r");
  while (f && fgets(line, sizeof(line), f)) {
    int n;
    char *dash = strstr(line, " - ");
    if (sscanf(line, " %d [", &n) == 1 && n == card && dash) {
      snprintf(card_name, sizeof(card_name), "%s", dash + 3);
      card_name[strcspn(card_name, "\r\n")] = '\0';
      break;
    }
  }
  if (f) fclose(f);
  snprintf(buf, size, "%s (%s)", *card_name ? card_name : "?", path + strlen("/dev/snd/"));
}

static int g_midi_fd = -1;

/* A blocking read on a thread of its own, handing the byte stream to the synth. */
static void *midi_read_thread(void *arg) {
  (void)arg;
  uint8_t buf[256];
  for (;;) {
    ssize_t n = read(g_midi_fd, buf, sizeof(buf));
    if (n <= 0) break;
    for (ssize_t j = 0; j < n; j++) spms1_midi_write(0, buf[j]);
  }
  fprintf(stderr, "\nMIDI input closed\n");
  return NULL;
}

static int midi_in_open(int i) {
  pthread_t thread;
  g_midi_fd = open(g_midi_devices.gl_pathv[i], O_RDONLY);
  if (g_midi_fd < 0) return 0;
  if (pthread_create(&thread, NULL, midi_read_thread, NULL) != 0) return 0;
  pthread_detach(thread);
  return 1;
}

#endif

/* ---- PortAudio, declared here and loaded at run time so that no headers or import library are
   needed to build ---- */

typedef int PaError;
typedef void PaStream;

typedef struct {
  int structVersion;
  int type;
  const char *name;
  int deviceCount;
  int defaultInputDevice;
  int defaultOutputDevice;
} PaHostApiInfo;

typedef struct {
  int structVersion;
  const char *name;
  int hostApi;
  int maxInputChannels;
  int maxOutputChannels;
  double defaultLowInputLatency;
  double defaultLowOutputLatency;
  double defaultHighInputLatency;
  double defaultHighOutputLatency;
  double defaultSampleRate;
} PaDeviceInfo;

typedef struct {
  int device;
  int channelCount;
  unsigned long sampleFormat;
  double suggestedLatency;
  void *hostApiSpecificStreamInfo;
} PaStreamParameters;

#define PA_FLOAT32            (0x00000001UL)
#define PA_CLIP_OFF           (0x00000001UL)
#define PA_OUTPUT_UNDERFLOWED (-9980)
#define PA_DIRECTSOUND        (1)
#define PA_MME                (2)
#define PA_ALSA               (8)
#define PA_JACK               (12)
#define PA_WASAPI             (13)

static PaError (*Pa_Initialize)(void);
static PaError (*Pa_Terminate)(void);
static const char *(*Pa_GetErrorText)(PaError);
static const char *(*Pa_GetVersionText)(void);
static int (*Pa_GetDefaultOutputDevice)(void);
static int (*Pa_HostApiTypeIdToHostApiIndex)(int);
static const PaHostApiInfo *(*Pa_GetHostApiInfo)(int);
static const PaDeviceInfo *(*Pa_GetDeviceInfo)(int);
static PaError (*Pa_OpenStream)(PaStream **, const PaStreamParameters *, const PaStreamParameters *,
                                double, unsigned long, unsigned long, void *, void *);
static PaError (*Pa_StartStream)(PaStream *);
static PaError (*Pa_WriteStream)(PaStream *, const void *, unsigned long);

static void *load_symbol(void *lib, const char *name) {
#if defined(_WIN32)
  void *p = (void *)GetProcAddress((HMODULE)lib, name);
#else
  void *p = dlsym(lib, name);
#endif
  if (!p) {
    fprintf(stderr, "PortAudio has no %s\n", name);
    exit(1);
  }
  return p;
}

#if defined(_WIN32)
/* A full path is loaded with its own folder searched for what it depends on, which is where
   MSYS2 keeps the rest of the DLLs it builds against. */
static void *load_library(const char *path) {
  int full = strchr(path, '\\') || strchr(path, '/');
  return (void *)(full ? LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH) : LoadLibraryA(path));
}

/* MSYS2's own install, then the one inside each RubyInstaller, whose folder carries the Ruby
   version in its name. */
static void *load_msys2_portaudio(void) {
  static const char *const dll = "\\msys64\\ucrt64\\bin\\libportaudio.dll";
  char path[MAX_PATH];
  WIN32_FIND_DATAA found;
  void *lib = NULL;
  snprintf(path, sizeof(path), "C:%s", dll);
  lib = load_library(path);
  HANDLE h = FindFirstFileA("C:\\Ruby*", &found);
  if (h == INVALID_HANDLE_VALUE) return lib;
  do {
    if (!lib && (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
      snprintf(path, sizeof(path), "C:\\%s%s", found.cFileName, dll);
      lib = load_library(path);
    }
  } while (!lib && FindNextFileA(h, &found));
  FindClose(h);
  return lib;
}
#endif

static void load_portaudio(void) {
  static const char *candidates[] = {
#if defined(_WIN32)
    "libportaudio.dll", "libportaudio-2.dll", "portaudio.dll",
#elif defined(__APPLE__)
    "libportaudio.dylib", "libportaudio.2.dylib", "/opt/homebrew/lib/libportaudio.dylib",
    "/usr/local/lib/libportaudio.dylib",
#else
    "libportaudio.so.2", "libportaudio.so",
#endif
  };
  void *lib = NULL;
  const char *env = getenv("SPMS1_PORTAUDIO_DLL");
  for (int i = -1; i < (int)(sizeof(candidates) / sizeof(candidates[0])) && !lib; i++) {
    const char *path = (i < 0) ? env : candidates[i];
    if (!path) continue;
#if defined(_WIN32)
    lib = load_library(path);
#else
    lib = dlopen(path, RTLD_NOW);
#endif
  }
#if defined(_WIN32)
  if (!lib) lib = load_msys2_portaudio();
#endif
  if (!lib) {
    fprintf(stderr, "PortAudio not found; set SPMS1_PORTAUDIO_DLL to its path\n");
    exit(1);
  }

  *(void **)&Pa_Initialize = load_symbol(lib, "Pa_Initialize");
  *(void **)&Pa_Terminate = load_symbol(lib, "Pa_Terminate");
  *(void **)&Pa_GetErrorText = load_symbol(lib, "Pa_GetErrorText");
  *(void **)&Pa_GetVersionText = load_symbol(lib, "Pa_GetVersionText");
  *(void **)&Pa_GetDefaultOutputDevice = load_symbol(lib, "Pa_GetDefaultOutputDevice");
  *(void **)&Pa_HostApiTypeIdToHostApiIndex = load_symbol(lib, "Pa_HostApiTypeIdToHostApiIndex");
  *(void **)&Pa_GetHostApiInfo = load_symbol(lib, "Pa_GetHostApiInfo");
  *(void **)&Pa_GetDeviceInfo = load_symbol(lib, "Pa_GetDeviceInfo");
  *(void **)&Pa_OpenStream = load_symbol(lib, "Pa_OpenStream");
  *(void **)&Pa_StartStream = load_symbol(lib, "Pa_StartStream");
  *(void **)&Pa_WriteStream = load_symbol(lib, "Pa_WriteStream");
}

/* ---- Audio, the sketch's side of the ffi_func interface ---- */

static uint32_t g_sample_rate = 48000;
static uint32_t g_audio_buffers = 2;
static uint32_t g_audio_buffer_words = 64;

static unsigned long g_frames = 256;
static int g_host_api_type = -1;
static PaStream *g_stream;
static float *g_out;
static unsigned long g_out_frames;
static unsigned long g_underflows;

void set_sample_rate(int32_t v) { g_sample_rate = (uint32_t)v; }
int32_t get_sample_rate(void) { return (int32_t)g_sample_rate; }
void set_audio_buffers(int32_t v) { g_audio_buffers = (uint32_t)v; }
int32_t get_audio_buffers(void) { return (int32_t)g_audio_buffers; }
void set_audio_buffer_words(int32_t v) { g_audio_buffer_words = (uint32_t)v; }
int32_t get_audio_buffer_words(void) { return (int32_t)g_audio_buffer_words; }

static PaError open_stream(int device) {
  if (device < 0) {
    fprintf(stderr, "No audio output device\n");
    return -1;
  }
  const PaDeviceInfo *info = Pa_GetDeviceInfo(device);
  PaStreamParameters params;
  params.device = device;
  params.channelCount = 2;
  params.sampleFormat = PA_FLOAT32;
  params.suggestedLatency = info->defaultLowOutputLatency;
  params.hostApiSpecificStreamInfo = NULL;
  PaError err = Pa_OpenStream(&g_stream, NULL, &params, (double)g_sample_rate, g_frames, PA_CLIP_OFF, NULL, NULL);
  fprintf(stderr, "%s %s, %s: %s\n", (err < 0) ? "Could not open" : "Audio out:",
          Pa_GetHostApiInfo(info->hostApi)->name, info->name,
          (err < 0) ? Pa_GetErrorText(err) : "open");
  return err;
}

void start_audio(void) {
  load_portaudio();
  PaError err = Pa_Initialize();
  if (err < 0) {
    fprintf(stderr, "Pa_Initialize: %s\n", Pa_GetErrorText(err));
    exit(1);
  }
  fprintf(stderr, "%s\n", Pa_GetVersionText());

  /* WASAPI in shared mode opens only at the device's own rate; the default API resamples. */
  err = -1;
  if (g_host_api_type >= 0) {
    int api = Pa_HostApiTypeIdToHostApiIndex(g_host_api_type);
    if (api >= 0 && Pa_GetHostApiInfo(api)->defaultOutputDevice >= 0) {
      err = open_stream(Pa_GetHostApiInfo(api)->defaultOutputDevice);
    }
  }
  if (err < 0) err = open_stream(Pa_GetDefaultOutputDevice());
  if (err < 0) exit(1);

  g_out = (float *)calloc(g_frames * 2, sizeof(float));
  Pa_StartStream(g_stream);
  fprintf(stderr, "%u Hz, %lu frames per write\n", (unsigned)g_sample_rate, g_frames);
}

void stop_audio(void) {}

/* Blocks in Pa_WriteStream while the output is full, which is what paces the synth loop, the way
   the I2S driver paces it on the device. */
void write_to_audio_buffer(float l, float r) {
  g_out[g_out_frames * 2] = l;
  g_out[g_out_frames * 2 + 1] = r;
  if (++g_out_frames < g_frames) return;
  g_out_frames = 0;
  PaError err = Pa_WriteStream(g_stream, g_out, g_frames);
  if (err == PA_OUTPUT_UNDERFLOWED) {
    g_underflows++;
  } else if (err < 0) {
    fprintf(stderr, "\nPa_WriteStream: %s\n", Pa_GetErrorText(err));
    exit(1);
  }
}

/* ---- Load measurement: main brackets one buffer's DSP with these ---- */

static double now_seconds(void) {
#if defined(_WIN32)
  static LARGE_INTEGER freq;
  LARGE_INTEGER t;
  if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
  QueryPerformanceCounter(&t);
  return (double)t.QuadPart / (double)freq.QuadPart;
#else
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

static double g_measure_start;
static double g_measure_total;
static double g_measure_max;
static unsigned long g_measure_buffers;
static double g_report_at;

void start_debug_measure(void) { g_measure_start = now_seconds(); }

void stop_debug_measure(void) {
  double t = now_seconds();
  double dt = t - g_measure_start;
  g_measure_total += dt;
  if (dt > g_measure_max) g_measure_max = dt;
  g_measure_buffers++;
  if (g_report_at == 0.0) g_report_at = t + 1.0;
  if (t < g_report_at) return;

  double budget = (double)g_audio_buffer_words / (double)g_sample_rate;
  double avg = g_measure_total / (double)g_measure_buffers;
  fprintf(stderr, "\rDSP %5.1f us avg (%4.1f%%), %6.1f us max / %4.0f us, underflows %lu   ",
          avg * 1e6, avg / budget * 100.0, g_measure_max * 1e6, budget * 1e6, g_underflows);
  g_measure_total = 0.0;
  g_measure_max = 0.0;
  g_measure_buffers = 0;
  g_report_at += 1.0;
}

#if !defined(__APPLE__)
/* sp_str.c's String#crypt calls libc's crypt, which Windows lacks and glibc keeps in libcrypt;
   nothing here reaches it. */
char *crypt(const char *key, const char *salt) {
  (void)key; (void)salt;
  return NULL;
}
#endif

/* ---- Entry ---- */

static void list_midi_inputs(void) {
  char name[256];
  int n = midi_in_count();
  for (int i = 0; i < n; i++) {
    midi_in_name(i, name, sizeof(name));
    fprintf(stderr, "%d: %s\n", i, name);
  }
  if (n == 0) fprintf(stderr, "No MIDI input found.\n");
}

static int find_midi_input(const char *spec) {
  char name[256];
  char *end;
  long index = strtol(spec, &end, 10);
  if (*spec && !*end) return (index >= 0 && index < midi_in_count()) ? (int)index : -1;
  for (int i = 0; i < midi_in_count(); i++) {
    midi_in_name(i, name, sizeof(name));
    if (strstr(name, spec)) return i;
  }
  return -1;
}

int main(int argc, char **argv) {
  const char *midi_spec = NULL;
  char line[256];
#if defined(_WIN32)
  g_host_api_type = PA_WASAPI;
#endif

  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--list")) {
      list_midi_inputs();
      return 0;
    } else if (!strcmp(argv[i], "--midi-in") && i + 1 < argc) {
      midi_spec = argv[++i];
    } else if (!strcmp(argv[i], "--sequencer")) {
      g_sequencer = 1;
    } else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
      g_frames = strtoul(argv[++i], NULL, 10);
    } else if (!strcmp(argv[i], "--host") && i + 1 < argc) {
      const char *h = argv[++i];
      g_host_api_type = !strcmp(h, "wasapi") ? PA_WASAPI : !strcmp(h, "mme") ? PA_MME :
                        !strcmp(h, "ds") ? PA_DIRECTSOUND : !strcmp(h, "alsa") ? PA_ALSA :
                        !strcmp(h, "jack") ? PA_JACK : -1;
    } else {
      fprintf(stderr, "usage: %s [--list] [--midi-in N|NAME] [--sequencer] [--frames N] [--host wasapi|mme|ds|alsa|jack|default]\n", argv[0]);
      return 1;
    }
  }

  if (!midi_spec && midi_in_count() > 0) {
    list_midi_inputs();
    fprintf(stderr, "MIDI input (Enter for none): ");
    if (fgets(line, sizeof(line), stdin)) {
      line[strcspn(line, "\r\n")] = '\0';
      if (*line) midi_spec = line;
    }
  }
  if (midi_spec) {
    int i = find_midi_input(midi_spec);
    char name[256];
    if (i < 0 || !midi_in_open(i)) {
      fprintf(stderr, "Could not open MIDI input %s\n", midi_spec);
      return 1;
    }
    midi_in_name(i, name, sizeof(name));
    fprintf(stderr, "MIDI in: %s\n", name);
  } else {
    fprintf(stderr, "Running without MIDI input.\n");
  }

  spms1_flush_to_zero();
  if (g_sequencer) spms1_sequencer_init(sequencer_write);
  Spms1_main();
  for (double frames = 0.0;; frames += (double)g_audio_buffer_words) {
    const char *cls, *msg;
    run_sequencer(frames, (double)g_sample_rate);
    if (spms1_process_buffer(&cls, &msg)) {
      fprintf(stderr, "%s (%s)\n", msg, cls);
      return 1;
    }
  }
}
