/* The USB descriptors for "main.c": a USB serial port and a USB MIDI port, as the sketch has them */
#include <string.h>
#include "pico/unique_id.h"
#include "tusb.h"

enum { ITF_CDC, ITF_CDC_DATA, ITF_MIDI, ITF_MIDI_STREAMING, ITF_TOTAL };
enum { STR_LANGUAGE, STR_MANUFACTURER, STR_PRODUCT, STR_SERIAL, STR_TOTAL };

#define EP_CDC_NOTIFICATION (0x81)
#define EP_CDC_OUT          (0x02)
#define EP_CDC_IN           (0x82)
#define EP_MIDI_OUT         (0x03)
#define EP_MIDI_IN          (0x83)

static const tusb_desc_device_t s_device = {
  .bLength            = sizeof(tusb_desc_device_t),
  .bDescriptorType    = TUSB_DESC_DEVICE,
  .bcdUSB             = 0x0200,
  .bDeviceClass       = TUSB_CLASS_MISC,  /* for the interface association of CDC */
  .bDeviceSubClass    = MISC_SUBCLASS_COMMON,
  .bDeviceProtocol    = MISC_PROTOCOL_IAD,
  .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
  .idVendor           = 0x2E8A,  /* Raspberry Pi */
  .idProduct          = 0x000F,  /* Pico 2 */
  .bcdDevice          = 0x0100,
  .iManufacturer      = STR_MANUFACTURER,
  .iProduct           = STR_PRODUCT,
  .iSerialNumber      = STR_SERIAL,
  .bNumConfigurations = 1,
};

static const uint8_t s_configuration[] = {
  TUD_CONFIG_DESCRIPTOR(1, ITF_TOTAL, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MIDI_DESC_LEN, 0, 250),
  TUD_CDC_DESCRIPTOR(ITF_CDC, 0, EP_CDC_NOTIFICATION, 8, EP_CDC_OUT, EP_CDC_IN, 64),
  TUD_MIDI_DESCRIPTOR(ITF_MIDI, 0, EP_MIDI_OUT, EP_MIDI_IN, 64),
};

uint8_t const *tud_descriptor_device_cb(void) {
  return (const uint8_t *)&s_device;
}

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
  (void)index;
  return s_configuration;
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
  (void)langid;
  static uint16_t s_string[1 + 32];
  char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
  const char *text;
  uint32_t length = 0;
  switch (index) {
  case STR_LANGUAGE:
    s_string[1] = 0x0409;
    s_string[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4);
    return s_string;
  case STR_MANUFACTURER:
    text = "ISGK Instruments";
    break;
  case STR_PRODUCT:
    text = "SPMS-1 (type-2)";
    break;
  case STR_SERIAL:
    pico_get_unique_board_id_string(serial, sizeof(serial));
    text = serial;
    break;
  default:
    return NULL;
  }
  for (; text[length] && length < 32; ++length) {
    s_string[1 + length] = (uint8_t)text[length];
  }
  s_string[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * length + 2));
  return s_string;
}
