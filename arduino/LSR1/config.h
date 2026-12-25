#pragma once

// =====================================================================
//  LSR1 -- body-distance -> BusDriver L0 (no gyro rotation)
//  Board: ESP32-S3 N16R8 (YD-ESP32-S3 / ESP32-S3-DevKitC-1 compatible board)
//  Sensor: VL53L8CX 8x8 ToF, used in 4x4 mode at 30 Hz
//  Display: 1.54" ST7789 240x240 SPI status LCD
//  Output: TCode v0.3 L0 only (L1/L2/R axes are left at BusDriver default)
//
//  The real LSR1 is a small strap-on module: its ToF measures the
//  body-to-device distance and its gyro measures device angle; the vendor
//  says it uses only L0 (single-direction movement) and R0 (rotation).
//  This project implements the distance -> L0 part. R0/gyro is omitted.
// =====================================================================

// ---------------------------------------------------------------------
// 1. VL53L8CX wiring (I2C mode)
//
// Module silkscreen may be:
//   VIN  GND  SDA/MOSI  SCL/CLK  LPn  NCS  SPI_I2C_N  INT  MISO
//
//   VIN        -> 3V3
//   GND        -> GND
//   SDA/MOSI   -> GPIO4
//   SCL/CLK    -> GPIO5
//   LPn        -> GPIO2  (or 3V3 and set TOF_LPN to -1)
//   NCS        -> leave open if the module has a 47k pull-down, else 47k to GND.
//                 Do NOT tie NCS to 3V3 in I2C mode.
//   SPI_I2C_N  -> GND (selects I2C mode)
//   INT, MISO  -> not connected
//
// Most red VL53L8CX breakout boards already have I2C pull-ups and a level
// shifter. Use 3.3 V for VIN: many level-shifting modules pull I/O up to
// VIN, so 5 V on VIN can put 5 V on SDA/SCL, which can damage the ESP32-S3.
// Only use 5 V if the module explicitly has a fixed 3.3 V logic side.
// Mount the module on the moving sleeve/prop with the lens facing the body.
// ---------------------------------------------------------------------
#define TOF_SDA       4
#define TOF_SCL       5
#define TOF_LPN       2

#define TOF_I2C_HZ    400000
// 4x4 mode is used so the TCode stream can run at 30 Hz. (8x8 is limited
// to 15 Hz; 4x4 supports up to 60 Hz.) The ToF also supports 1..60 Hz.
#define TOF_RANGING_HZ 30

// ---------------------------------------------------------------------
// 2. Body-distance measurement
//
// Valid zones are filtered to [DIST_MIN_MM, DIST_MAX_MM]. The firmware
// finds the closest connected cluster of valid zones (the body), takes the
// median distance of that cluster, and smooths it with an EMA.
//
// Keep DIST_MAX_MM below the distance of the room background behind the
// body. If the body is 10-35 cm away and the room wall is > 60 cm away,
// 450 mm is a good window. If the background is closer, lower this value.
// ---------------------------------------------------------------------
#define DIST_MIN_MM     30
#define DIST_MAX_MM     450
#define DIST_CLUSTER_MM 80.0f   // zones within this depth difference join the body cluster
#define DIST_MIN_ZONES  2       // require at least 2 zones; rejects single-zone glitches
#define DIST_EMA        0.35f   // 0..1; lower = smoother but slower

// ---------------------------------------------------------------------
// 3. Distance -> TCode L0
//
// L0 = 5000 at the zero distance. Moving the device away from the body
// increases the distance; with SIGN_L0=+1, L0 becomes > 5000. Moving it
// toward the body makes L0 < 5000.
//
// HALF_RANGE_L0_MM is the distance change that reaches 0 or 9999. 150 mm
// gives a full 300 mm (30 cm) stroke around the zero position, which suits
// a sleeve held roughly 15-35 cm from the body.
//
// The original LSR1 leaves the meaning of L0 to BusDriver's "L0
// Direction" setting (e.g. +Forward, +Up, -Forward). Pick the direction in
// BusDriver; flip SIGN_L0 if you want the opposite mapping.
// ---------------------------------------------------------------------
#define HALF_RANGE_L0_MM 150.0f
#define SIGN_L0          (+1.0f)

// If no valid body cluster is seen for this long, L0 goes to 5000.
#define TARGET_LOST_MS   300

// ---------------------------------------------------------------------
// 4. Zeroing / initialization button
//
// LSR1 uses the ESP32-S3 board's onboard BOOT button (GPIO0) plus
// optional auto-zero:
//   - Short press BOOT: capture the current distance as neutral (5000).
//   - Long press BOOT (~1.3 s): pause/resume; neutral is sent while paused.
//   - AUTO_ZERO=1: after the device is held still for ~1 s, the current
//     distance is captured automatically.
//
// Do NOT hold BOOT while applying power or pressing RESET: GPIO0 low at
// boot selects the ROM download mode. After boot it is safe to press.
// Set BUTTON_PIN to 6 for an external button to GND, or -1 to disable.
// ---------------------------------------------------------------------
#define BUTTON_PIN          0
#define BUTTON_DEBOUNCE_MS  30
#define BUTTON_LONG_MS      1300

#define AUTO_ZERO           1
#define AUTO_ZERO_MIN_MM    40
#define AUTO_ZERO_MAX_MM    350
#define AUTO_ZERO_STABLE_MS 1000
#define AUTO_ZERO_JITTER_MM 20.0f

// ---------------------------------------------------------------------
// 5. Status RGB LED
//
// The YD-ESP32-S3 board has a WS2812 RGB LED on GPIO48. It replaces the
// LCD in this no-screen build:
//   blue breathing   = waiting for a stable body distance to zero
//   green solid      = zeroed, armed, tracking
//   amber blink      = zeroed but body out of range / no target
//   magenta blink    = paused (long press BOOT)
//   red fast blink   = VL53L8CX not found / not responding
//   cyan flash       = zero captured
//   white slow blink = UDP-only build, WiFi or BUSDRIVER_IP not ready
//
// Set ENABLE_STATUS_LED to 0 if your board has no WS2812 or uses GPIO48
// for something else.
// ---------------------------------------------------------------------
#define ENABLE_STATUS_LED  1
#define STATUS_LED_PIN     48
#define LED_BRIGHTNESS     40     // 0..255; 40 is already quite visible

// ---------------------------------------------------------------------
// 6. 1.54" ST7789 240x240 status display (SPI)
//
// The screen's SCL/SDA labels are SPI clock/data, NOT I2C. It shares the
// board's FSPI pins and does not conflict with the ToF's I2C pins.
//
//   GND -> GND        VCC -> 3V3
//   SCL -> GPIO12     SDA -> GPIO11
//   RST -> GPIO8      DC  -> GPIO9
//   CS  -> GPIO10     BL  -> GPIO7 (or 3V3)
//
// TFT_MISO is not connected on the 8-pin display header; GPIO13 is only
// passed to SPI.begin() as a dummy MISO and is not wired to the screen.
// Set ENABLE_DISPLAY to 0 if you do not fit the screen.
// ---------------------------------------------------------------------
#define ENABLE_DISPLAY     1
#define TFT_SCK            12
#define TFT_MISO           13   // not connected on the display; dummy for SPI.begin
#define TFT_MOSI           11
#define TFT_CS             10
#define TFT_DC             9
#define TFT_RST            8
#define TFT_BL             7    // -1 if the backlight is tied to 3V3
#define TFT_ROTATION       0    // 0..3; adjust if the screen is upside down
#define TFT_SPI_HZ         20000000
#define TFT_UPDATE_MS      200

// ---------------------------------------------------------------------
// 7. Communication with BusDriver
//
// Default: USB serial TCode. Connect the board's USB-UART ("COM") port to
// the PC. In BusDriver choose Values source = Serial, the COM port, and
// 115200 baud. (The real LSR1 also enumerates as a serial port.)
//
// For WiFi: set TCODE_USE_UDP to 1, fill in WIFI_SSID/WIFI_PASS and the
// PC's IP in BUSDRIVER_IP, reflash, then choose Values source = Udp and
// port 8889 in BusDriver. ESP32-S3 only supports 2.4 GHz WiFi.
//
// DEBUG_SERIAL=1 prints logs on the same USB serial port. It cannot be
// combined with TCODE_USE_SERIAL=1; use it with UDP or for diagnostics.
// ---------------------------------------------------------------------
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASS       "YOUR_WIFI_PASSWORD"
#define BUSDRIVER_IP    "192.168.1.100"
#define BUSDRIVER_PORT  8889
#define UDP_LOCAL_PORT  8888
#define WIFI_RETRY_MS   5000

#define TCODE_USE_SERIAL 1
#define TCODE_USE_UDP    0
#define DEBUG_SERIAL     0
#define SERIAL_BAUD      115200

#define TCODE_KEEPALIVE_MS 100
#define TOF_POLL_MS        5
#define TOF_RETRY_MS       1000
