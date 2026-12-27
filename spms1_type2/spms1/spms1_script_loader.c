/*
 * MIDI Synthesizer SPMS-1 (type-2): a script sent over MIDI by the editor, kept in the flash, and run (a trial)
 *
 * SysEx, F0 7D 53 31, the channel (not looked at), a command, its data, F7; 21 bits are 3 bytes, and 35 bits 5, the
 * lowest 7 bits first:
 *   10 Begin  the slot (0), SPMS1_SCRIPT_VERSION that it needs, the size (21 bits), its CRC-32 (35 bits), the name
 *   11 Data   the number of the part (14 bits), and up to 56 bytes, each 7 of them as 8: their bits 7, then the rest
 *   12 End    checks the whole, writes it to the flash, and runs it
 *   13 Clear  erases the one kept, and stops it
 *   14 Query
 * Each is answered, on the port that it came from, with
 *   18        the command, the result, the number of the part, SPMS1_SCRIPT_VERSION here, what the script does
 *             (g_spms1_script_stopped), the size kept (21 bits), the size of the name, the name, and the last line printed
 * From Begin on, the script is stopped, as its VM's memory takes the new one. One that does not come whole is dropped,
 * and the one kept runs again.
 */
#include "spms1_script_vm.h"

#if defined(SPMS1_SCRIPT)

#include <string.h>

#include "spms1_script.h"
#include "spms1_synth.h"

enum { BEGIN = 0x10, DATA, END, CLEAR, QUERY, ANSWER = 0x18 };
enum { OK, OUT_OF_ORDER, TOO_LARGE, BROKEN, OTHER_VERSION, NOT_WRITTEN };

#define MESSAGE_SIZE (96)
#define PART_SIZE (56)
#define NAME_SIZE (32)
#define ANSWER_LINE_SIZE (60)
#define RECEIVE_TIMEOUT_US (3000000)

/* The first page of the flash of the script; the bytecode is after it */
typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t size;
  uint32_t crc;
  char name[NAME_SIZE];
} header_t;
#define MAGIC (0x31637353u)  /* "Ssc1" */
#define HEADER_SIZE (256)

static uint8_t s_message[MESSAGE_SIZE];
static uint32_t s_message_size = 0;  /* 0: none; MESSAGE_SIZE + 1: not for here */
static uint8_t s_message_port = 0;

static uint8_t *s_buffer = 0;  /* while a script is received */
static uint32_t s_buffer_size = 0;
static uint32_t s_received = 0;
static uint32_t s_part = 0;
static uint32_t s_received_us = 0;
static header_t s_header;

static uint8_t s_asked = 0;  /* a command to be done by spms1_script_loader_run */
static uint8_t s_asked_port = 0;
static uint8_t s_answer = 0;  /* a command to be answered */
static uint8_t s_answer_port = 0;
static uint8_t s_answer_result = 0;

/* The last line that the script printed. Of an exception it is the message: not where it was called from, in the lines after it,
   which begin with a tab, and without "Exception(vm_id=1): " before it. */
#define LINE_SIZE (64)
static char s_line[LINE_SIZE] = "";
static char s_next_line[LINE_SIZE + 24];
static uint32_t s_next_size = 0;

int spms1_script_print(const char *text, int size) {
  static const char exception[] = "Exception(vm_id=";
  for (int i = 0; i < size; ++i) {
    char c = text[i];
    if (c == '\n') {
      s_next_line[s_next_size] = 0;
      s_next_size = 0;
      const char *line = s_next_line;
      if (line[0] == '\t') {
        continue;
      }
      const char *message = strncmp(line, exception, sizeof(exception) - 1) ? 0 : strstr(line, "): ");
      strncpy(s_line, message ? message + 3 : line, LINE_SIZE - 1);
    } else if (s_next_size < sizeof(s_next_line) - 1 && ((c >= ' ' && c <= '~') || (c == '\t' && s_next_size == 0))) {
      s_next_line[s_next_size++] = c;
    }
  }
  return size;
}

#if SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBYC
int mrbc_hal_write(int fd, const void *buf, int nbytes) { return spms1_script_print((const char *)buf, nbytes); }
#endif

const char *spms1_script_last_line(void) { return s_line; }

void spms1_script_clear_line(void) {
  s_line[0] = 0;
  s_next_size = 0;
}

static uint32_t crc32(const uint8_t *data, uint32_t size) {
  uint32_t crc = 0xFFFFFFFFu;
  for (uint32_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0);
    }
  }
  return ~crc;
}

static uint32_t bits(const uint8_t *data, int count) {
  uint32_t value = 0;
  for (int i = 0; i < count; ++i) {
    value |= (uint32_t)data[i] << (7 * i);
  }
  return value;
}

/* The script in the flash, or NULL. Whether its CRC is right is looked at once, before it is run. */
static const header_t *kept(void) {
  const uint8_t *flash = spms1_script_flash();
  const header_t *header = (const header_t *)flash;
  if (!flash || header->magic != MAGIC || header->size == 0 || header->size > SPMS1_SCRIPT_FLASH_SIZE - HEADER_SIZE) {
    return 0;
  }
  return header;
}

const uint8_t *spms1_script_kept(void) {
  const header_t *header = kept();
  if (!header || header->version > SPMS1_SCRIPT_VERSION) {
    return 0;
  }
  const uint8_t *bytecode = (const uint8_t *)header + HEADER_SIZE;
  return (crc32(bytecode, header->size) == header->crc) ? bytecode : 0;
}

static void answer(uint8_t port, uint8_t command, uint8_t result) {
  s_answer_port = port;
  s_answer_result = result;
  s_answer = command;
}

static void begin(const uint8_t *data, uint32_t size) {
  if (size < 10 || size > 10 + NAME_SIZE || data[0] != 0) {
    answer(s_message_port, BEGIN, BROKEN);
    return;
  }
  uint32_t script_size = bits(&data[2], 3);
  if (data[1] > SPMS1_SCRIPT_VERSION) {
    answer(s_message_port, BEGIN, OTHER_VERSION);
    return;
  }
  if (!spms1_script_flash()) {
    answer(s_message_port, BEGIN, NOT_WRITTEN);
    return;
  }
  uint8_t *buffer = spms1_script_stop(&s_buffer_size);
  if (script_size == 0 || script_size > s_buffer_size - HEADER_SIZE || script_size > SPMS1_SCRIPT_FLASH_SIZE - HEADER_SIZE) {
    s_buffer = 0;
    spms1_script_init();
    answer(s_message_port, BEGIN, TOO_LARGE);
    return;
  }
  memset(&s_header, 0, sizeof(s_header));
  s_header.magic = MAGIC;
  s_header.version = data[1];
  s_header.size = script_size;
  s_header.crc = bits(&data[5], 5);
  memcpy(s_header.name, &data[10], size - 10);
  s_buffer = buffer;
  s_received = 0;
  s_part = 0;
  answer(s_message_port, BEGIN, OK);
}

static void take_data(const uint8_t *data, uint32_t size) {
  uint32_t part = (size >= 2) ? bits(data, 2) : 0;
  if (!s_buffer || size < 4 || part > s_part) {
    answer(s_message_port, DATA, OUT_OF_ORDER);
    return;
  }
  if (part == s_part) {  /* one before it is only answered again */
    uint32_t received = s_received;
    for (uint32_t i = 2; i < size; i += 8) {
      for (uint32_t j = 1; j < 8 && i + j < size; ++j) {
        if (received >= s_header.size) {
          answer(s_message_port, DATA, BROKEN);
          return;
        }
        s_buffer[received++] = data[i + j] | (uint8_t)(((data[i] >> (j - 1)) & 1) << 7);
      }
    }
    s_received = received;
    ++s_part;
  }
  answer(s_message_port, DATA, OK);
}

static void take_message(const uint8_t *message, uint32_t size) {
  const uint8_t *data = &message[6];
  size -= 6;
  switch (message[5]) {
  case BEGIN:
    begin(data, size);
    break;
  case DATA:
    take_data(data, size);
    break;
  case END:
  case CLEAR:
    s_asked_port = s_message_port;
    s_asked = message[5];
    break;
  case QUERY:
    answer(s_message_port, QUERY, OK);
    break;
  }
}

void spms1_script_loader_write(uint8_t port, uint8_t byte) {
  static const uint8_t head[4] = {0xF0, 0x7D, 0x53, 0x31};
  if (byte >= 0xF8) {
    return;
  }
  if (byte == 0xF0) {
    s_message_port = port;
    s_message[0] = byte;
    s_message_size = 1;
    return;
  }
  if (s_message_size == 0 || port != s_message_port) {
    return;
  }
  if (byte >= 0x80) {
    if (byte == 0xF7 && s_message_size >= 6 && s_message_size <= MESSAGE_SIZE) {
      take_message(s_message, s_message_size);
    }
    s_message_size = 0;
    return;
  }
  if (s_message_size >= MESSAGE_SIZE || (s_message_size < 4 && byte != head[s_message_size])) {
    s_message_size = 0;
    return;
  }
  s_message[s_message_size++] = byte;
}

uint32_t spms1_script_loader_read(uint8_t port, uint8_t *data, uint32_t size) {
  if (!s_answer || port != s_answer_port || size < 16 + NAME_SIZE + ANSWER_LINE_SIZE + 1) {
    return 0;
  }
  const header_t *header = kept();
  uint32_t kept_size = header ? header->size : 0;
  uint32_t name_size = header ? strnlen(header->name, NAME_SIZE) : 0;
  uint32_t part = s_part ? s_part - 1 : 0;
  uint8_t *p = data;
  *p++ = 0xF0;
  *p++ = 0x7D;
  *p++ = 0x53;
  *p++ = 0x31;
  *p++ = 0;
  *p++ = ANSWER;
  *p++ = s_answer;
  *p++ = s_answer_result;
  *p++ = part & 0x7F;
  *p++ = (part >> 7) & 0x7F;
  *p++ = SPMS1_SCRIPT_VERSION;
  *p++ = (uint8_t)(g_spms1_script_stopped & 0x7F);
  *p++ = kept_size & 0x7F;
  *p++ = (kept_size >> 7) & 0x7F;
  *p++ = (kept_size >> 14) & 0x7F;
  *p++ = (uint8_t)name_size;
  for (uint32_t i = 0; i < name_size; ++i) {
    *p++ = header->name[i] & 0x7F;
  }
  const char *line = spms1_script_last_line();
  for (int i = 0; i < ANSWER_LINE_SIZE && line[i]; ++i) {
    *p++ = line[i] & 0x7F;
  }
  *p++ = 0xF7;
  s_answer = 0;
  return (uint32_t)(p - data);
}

static uint8_t end(void) {
  uint8_t result = OK;
  if (!s_buffer) {
    return OUT_OF_ORDER;
  }
  if (s_received != s_header.size || crc32(s_buffer, s_received) != s_header.crc) {
    result = BROKEN;
  } else {
    uint8_t page[HEADER_SIZE];
    memset(page, 0xFF, sizeof(page));
    memcpy(page, &s_header, sizeof(s_header));
    memset(s_buffer + s_received, 0xFF, HEADER_SIZE - 1);  /* the rest of the last page */
    spms1_script_flash_write(page, s_buffer, s_received);
    if (!spms1_script_kept()) {
      result = NOT_WRITTEN;
    }
  }
  s_buffer = 0;
  spms1_script_init();
  return result;
}

int spms1_script_loader_run(uint32_t now_us) {
  uint8_t asked = s_asked;
  if (asked) {
    s_asked = 0;
    uint8_t result = OK;
    if (asked == END) {
      result = end();
    } else {
      uint32_t size;
      spms1_script_stop(&size);
      s_buffer = 0;
      if (kept()) {
        spms1_script_flash_write(0, 0, 0);
        result = kept() ? NOT_WRITTEN : OK;
      }
      spms1_script_init();
    }
    answer(s_asked_port, asked, result);
    return 1;
  }
  if (!s_buffer) {
    s_received_us = now_us;
    return 0;
  }
  static uint32_t s_last = 0;
  uint32_t progress = s_part + 1;
  if (s_last != progress) {
    s_last = progress;
    s_received_us = now_us;
  } else if (now_us - s_received_us > RECEIVE_TIMEOUT_US) {
    s_buffer = 0;
    spms1_script_init();
  }
  return 1;
}

#endif  /* SPMS1_SCRIPT */
