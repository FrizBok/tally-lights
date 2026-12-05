// Operating panel of the station on the Olimex ESP32-POE-ISO.
//
// Everything goes to the UEXT connector (10-pin, 2.54 mm) and the on-board
// button, so the board needs no soldering:
//
//   UEXT pin  GPIO  connected to
//   1               3.3 V for OLED and pull-ups
//   2               GND (OLED, encoder C, encoder switch, pair button)
//   5         16    OLED SCL (I2C)
//   6         13    OLED SDA (I2C)
//   9         14    encoder A (internal pull-up)
//   3         4     encoder B (internal pull-up)
//   10        5     encoder push switch (internal pull-up)
//   7         15    status LED: one WS2812B (5 V, data via 330 Ohm), front panel
//   -         34    pair button: on-board BUT1; a front button is wired in
//                   parallel to BUT1 (input only, pull-up on the board)
//
// GPIO 12, 17-19, 21-23, 25-27 belong to Ethernet; 35/39 sense power.
#pragma once

#include <cstdint>

namespace pins {
constexpr int kOledScl = 16;
constexpr int kOledSda = 13;
constexpr int kEncoderA = 14;
constexpr int kEncoderB = 4;
constexpr int kEncoderSwitch = 5;
constexpr int kPairButton = 34;
constexpr int kStatusLed = 15;
}  // namespace pins

namespace hw {
// Encoders with as many pulses as detents (e.g. 20/20, 15/15): 4 Gray
// transitions per detent. With half as many pulses as detents (12 pulses /
// 24 detents) use 2. If one click moves two entries, set 4; if it takes two
// clicks to move one entry, set 2.
constexpr std::uint8_t kEncoderTransitionsPerDetent = 4;
// Holding the knob this long means "back".
constexpr std::uint32_t kBackHoldMs = 800;
constexpr std::uint8_t kStatusLedBrightness = 30;  // indoor, next to monitors
}  // namespace hw
