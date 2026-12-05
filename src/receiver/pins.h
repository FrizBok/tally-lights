// Wiring of the receiver prototype on a Seeed XIAO ESP32-S3.
//
//   XIAO pin  GPIO  connected to
//   D0        1     battery voltage via 2 x 100 kOhm divider (Bat+ -> D0 -> GND)
//   D1        2     front light bar (8 x WS2812B), data in (330 Ohm series resistor)
//   D2        3     back WS2812B LED, data in (330 Ohm series resistor)
//   D3        4     push button to GND (internal pull-up)
//   D4        5     OLED SDA
//   D5        6     OLED SCL
//   D6, D7, D9, D10 free
//   D8        7     variant B only: USB-C input voltage via 2 x 100 kOhm divider
//                   (D0 then measures the supercap instead of the cell)
//   5V / GND        5 V boost output of the battery module (variant A; the
//                   slide switch on the board sits between charger and boost)
//
// The OLED is mounted upside down (pins at the bottom), so the picture is
// rotated by 180 degrees in main.cpp. Build guide: docs/bauanleitung-empfaenger.md
#pragma once

#include <cstdint>

namespace pins {
constexpr int kBatteryAdc = 1;
constexpr int kFrontLeds = 2;
constexpr int kBackLeds = 3;
constexpr int kButton = 4;
constexpr int kSda = 5;
constexpr int kScl = 6;
constexpr int kUsbSenseAdc = 7;  // variant B
}  // namespace pins

namespace hw {
constexpr std::uint16_t kFrontLedCount = 8;  // light bar behind the front diffuser
constexpr std::uint16_t kBackLedCount = 1;
constexpr std::uint8_t kBackBrightness = 40;  // operator side, fixed and dim
constexpr float kBatteryDivider = 2.0f;       // 100k / 100k
constexpr float kUsbSenseDivider = 2.0f;      // variant B, 100k / 100k
// Above this the cell must be on the charger (USB power present).
constexpr std::uint16_t kChargingMillivolts = 4230;
}  // namespace hw
