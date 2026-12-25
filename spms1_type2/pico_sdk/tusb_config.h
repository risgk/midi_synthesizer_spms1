/* TinyUSB for "main.c": a USB MIDI port and a USB serial port */
#ifndef TUSB_CONFIG_H
#define TUSB_CONFIG_H

#define BOARD_TUD_RHPORT        (0)
#define CFG_TUD_ENABLED         (1)
#define CFG_TUD_ENDPOINT0_SIZE  (64)
#define CFG_TUD_CDC             (1)
#define CFG_TUD_CDC_RX_BUFSIZE  (64)
#define CFG_TUD_CDC_TX_BUFSIZE  (256)
#define CFG_TUD_MIDI            (1)
#define CFG_TUD_MIDI_RX_BUFSIZE (64)
#define CFG_TUD_MIDI_TX_BUFSIZE (64)

#endif
