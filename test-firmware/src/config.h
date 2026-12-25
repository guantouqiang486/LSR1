#pragma once

// =====================================================================
//  No-sensor bench-test firmware for the LSR1.
//  It does NOT read the VL53L8CX; it only sends a TCode L0 sine sweep
//  and shows the current value/status on the 1.54" ST7789 display.
// =====================================================================

// 1.54" ST7789 240x240, 8-pin SPI header: GND VCC SCL SDA RST DC CS BL
// The screen's SCL/SDA are SPI clock/data, NOT I2C.
#define ENABLE_DISPLAY     1
#define TFT_SCK            12
#define TFT_MISO           13   // not connected on the display; dummy for SPI.begin
#define TFT_MOSI           11
#define TFT_CS             10
#define TFT_DC             9
#define TFT_RST            8
#define TFT_BL             7    // -1 if the backlight is tied to 3V3
#define TFT_ROTATION       0
#define TFT_SPI_HZ         20000000
#define TFT_UPDATE_MS      200

// Onboard WS2812: purple breathing in test mode.
#define LED_PIN            48
#define LED_BRIGHTNESS     40

// L0 sine sweep: center +/- amplitude, period in ms.
#define L0_CENTER          5000
#define L0_AMPLITUDE       4000   // 1000..9000
#define L0_PERIOD_MS       4000
