// Wiring of the receiver prototype on a Seeed XIAO ESP32-S3.
//
//   XIAO pin  GPIO  connected to
//   D0        1     battery voltage via 2 x 100 kOhm divider (Bat+ -> D0 -> GND)
//   D1        2     front light bar (8 x WS2812B), data in (330 Ohm series resistor)
//   D2        3     back WS2812B LED, data in (330 Ohm series resistor)
//   D3        4     push button to GND (internal pull-up); also wakes from
//                   deep sleep, so it must stay on an RTC GPIO
//   D4        5     OLED SDA
//   D5        6     OLED SCL
//   D9        8     variant A: LED power switch via 100 kOhm to a BC547 base.
//                   High = LEDs powered (the BC547 pulls the gate of the AO3401
//                   P-MOSFET low). In deep sleep the internal RTC pull-down
//                   keeps it low, so the LEDs draw nothing.
//   D6, D7, D10     free
//   D8        7     variant B only: USB-C input voltage via 2 x 100 kOhm divider
//                   (D0 then measures the supercap instead of the cell)
//   5V / GND        5 V boost output of the battery module (variant A: XIAO
//                   directly, LEDs through the AO3401)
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
constexpr int kLedPower = 8;     // variant A, D9
}  // namespace pins

namespace hw {
constexpr std::uint16_t kFrontLedCount = 8;  // light bar behind the front diffuser
constexpr std::uint16_t kBackLedCount = 1;
constexpr std::uint8_t kBackBrightness = 40;  // operator side, fixed and dim
constexpr float kBatteryDivider = 2.0f;       // 100k / 100k
constexpr float kUsbSenseDivider = 2.0f;      // variant B, 100k / 100k
// Above this the cell must be on the charger (USB power present).
constexpr std::uint16_t kChargingMillivolts = 4230;
// Switched off: the button must be held this long to switch on again.
constexpr std::uint32_t kPowerOnHoldMs = 1000;
}  // namespace hw
