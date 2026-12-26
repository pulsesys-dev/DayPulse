// DayPulse - board pins and build options for the Guition JC4827W543 (C = capacitive, R = resistive).
// One firmware runs on both: the touch controller is detected at start-up.
#pragma once

#define DP_VERSION "b1.3.1"

// 4.3" NV3041A panel, 480x272, quad SPI
#define LCD_CS 45
#define LCD_SCK 47
#define LCD_D0 21
#define LCD_D1 48
#define LCD_D2 40
#define LCD_D3 39
#define LCD_BL 1
#define LCD_W 480
#define LCD_H 272
#define LCD_SPEED_HZ 32000000

// GT911 capacitive touch (JC4827W543C)
#define CTP_SDA 8
#define CTP_SCL 4
#define CTP_INT 3
#define CTP_RST 38

// XPT2046 resistive touch (JC4827W543R), on the SD card's SPI bus
#define RTP_SCK 12
#define RTP_MOSI 11
#define RTP_MISO 13
#define RTP_CS 38
#define RTP_IRQ 3

// NS4168 I2S speaker amplifier (speaker socket P7, JST 1.25 2-pin)
#define I2S_BCLK 42
#define I2S_LRCK 2
#define I2S_DOUT 41

// Firmware updates: the newest GitHub release of this repo, asset DayPulse-app.bin
#define GH_REPO "pulsesys-dev/DayPulse"
#define GH_ASSET "DayPulse-app.bin"
#define UPDATE_CHECK_HOURS 24

#define AP_PASSWORD ""            // setup hotspot password ("" = open)
#define SYNC_BINS_HOURS 6         // council refresh
#define SYNC_CAL_HOURS (24 * 7)   // holidays + school terms refresh
#define RETRY_MIN 15              // after a failed sync
