// No-sensor bench test firmware for the LSR1.
//
// This does NOT talk to the VL53L8CX. It sends a smooth TCode L0 sine
// sweep (5000 +/- 4000, period 4 s) on USB serial at about 30 Hz and shows
// the current L0 value on the 1.54" ST7789 display. Use it to verify the
// ESP32-S3 USB-UART / COM port, the flashed image, BusDriver Serial,
// target selection, L0 Range and L0 Direction while the ToF is in transit.
//
// LED: purple breathing. After the ToF arrives, flash the normal firmware
// (LSR1_esp32s3_16MB.bin); this test build never reads the ToF.

#include <Arduino.h>
#include <SPI.h>
#include <math.h>
#include <stdio.h>

#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <esp32-hal-rgb-led.h>

#include "config.h"

namespace {

Adafruit_ST7789 tft(TFT_CS, TFT_DC, TFT_RST);

constexpr uint16_t kColWhite = 0xFFFF;
constexpr uint16_t kColCyan = 0x07FF;
constexpr uint16_t kColGreen = 0x07E0;
constexpr uint16_t kColRed = 0xF800;
constexpr uint16_t kColMagenta = 0xF81F;
constexpr uint16_t kColGray = 0x8410;

int currentL0 = L0_CENTER;
uint32_t lastUiMs = 0;

uint8_t scaleLed(uint8_t c) {
  return static_cast<uint8_t>((static_cast<uint16_t>(c) * LED_BRIGHTNESS) / 255U);
}

void updateLed() {
  const uint32_t now = millis();
  const float phase = static_cast<float>(now % 2200U) / 2200.0f;
  const float level = 0.25f + 0.75f * (0.5f - 0.5f * cosf(6.2831853f * phase));
  const uint8_t v = static_cast<uint8_t>(255.0f * level);
  neopixelWrite(LED_PIN, scaleLed(v), 0, scaleLed(v));
}

void drawCentered(const char *text, int16_t y, uint8_t size, uint16_t color) {
  tft.setTextSize(size);
  tft.setTextColor(color, 0x0000);
  int16_t x1 = 0, y1 = 0;
  uint16_t w = 0, h = 0;
  tft.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  tft.setCursor((240 - static_cast<int>(w)) / 2 - x1, y - y1);
  tft.print(text);
}

void uiInit() {
  if (TFT_BL >= 0) {
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);
  }
  SPI.begin(TFT_SCK, TFT_MISO, TFT_MOSI, TFT_CS);
  tft.init(240, 240, SPI_MODE0);
  tft.setSPISpeed(TFT_SPI_HZ);
  tft.setRotation(TFT_ROTATION);
  tft.setTextWrap(false);
  tft.fillScreen(0x0000);
}

void uiDraw() {
  tft.fillScreen(0x0000);

  // Header
  tft.setTextSize(2);
  tft.setTextColor(kColCyan, 0x0000);
  tft.setCursor(4, 4);
  tft.print("LSR1");
  tft.setTextSize(1);
  tft.setTextColor(kColMagenta, 0x0000);
  int16_t x1 = 0, y1 = 0;
  uint16_t w = 0, h = 0;
  tft.getTextBounds("TEST", 0, 0, &x1, &y1, &w, &h);
  tft.setCursor(236 - static_cast<int>(w) - x1, 7);
  tft.print("TEST");

  drawCentered("TEST FIRMWARE", 32, 2, kColMagenta);
  drawCentered("NO ToF READ", 54, 1, kColGray);

  // L0 value / bar
  tft.setTextSize(1);
  tft.setTextColor(kColGray, 0x0000);
  tft.setCursor(8, 82);
  tft.print("L0 (TCode)");
  char buf[16];
  snprintf(buf, sizeof(buf), "%04d", currentL0);
  tft.setTextSize(4);
  tft.setTextColor(kColWhite, 0x0000);
  tft.setCursor(62, 94);
  tft.print(buf);

  const int16_t bx = 8;
  const int16_t by = 150;
  const int16_t bw = 224;
  const int16_t bh = 16;
  tft.drawRect(bx - 1, by - 1, bw + 2, bh + 2, kColGray);
  tft.fillRect(bx, by, bw, bh, 0x0000);
  const int16_t fillW = static_cast<int16_t>((currentL0 * bw) / 9999);
  if (fillW > 0) tft.fillRect(bx, by, fillW, bh, kColMagenta);
  tft.drawFastVLine(bx + bw / 2, by - 2, bh + 4, kColWhite);

  tft.setTextSize(1);
  tft.setTextColor(kColGray, 0x0000);
  tft.setCursor(8, 176);
  tft.print("1000");
  tft.setCursor(104, 176);
  tft.print("5000");
  tft.setCursor(194, 176);
  tft.print("9000");

  // Footer
  tft.setTextColor(kColGray, 0x0000);
  tft.setCursor(8, 192);
  tft.print("Serial 115200  TCode L0 only");
  tft.setCursor(8, 204);
  tft.print("BusDriver: Serial / COM / Start");
  tft.setCursor(8, 216);
  tft.print("L0 sine 1000..9000, 4 s period");
  tft.setCursor(8, 228);
  tft.setTextColor(kColMagenta, 0x0000);
  tft.print("LED purple = test mode");
}

void updateDisplay() {
  const uint32_t now = millis();
  if (now - lastUiMs < TFT_UPDATE_MS) return;
  lastUiMs = now;
  uiDraw();
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(500);
  uiInit();
  updateLed();
  lastUiMs = 0;
}

void loop() {
  const uint32_t now = millis();
  const float phase = static_cast<float>(now % L0_PERIOD_MS) /
                      static_cast<float>(L0_PERIOD_MS);
  int l0 = L0_CENTER +
           static_cast<int>(static_cast<float>(L0_AMPLITUDE) *
                            sinf(6.2831853f * phase));
  if (l0 < 0) l0 = 0;
  if (l0 > 9999) l0 = 9999;
  currentL0 = l0;

  char line[24];
  const int n = snprintf(line, sizeof(line), "L0%04d\n", currentL0);
  if (n > 0 && n < static_cast<int>(sizeof(line))) {
    Serial.write(reinterpret_cast<const uint8_t *>(line), static_cast<size_t>(n));
  }

  updateLed();
  updateDisplay();
  delay(33);  // about 30 Hz
}
