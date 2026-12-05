// Operating panel of the station on the Olimex ESP32-POE-ISO.
//
// The front board (display, encoder, on/off key, light ring) is wired to the UEXT
// connector (10-pin, 2.54 mm) plus one wire from EXT2 for the backlight:
//
//   UEXT pin  GPIO  connected to
//   1               3.3 V (display, encoder common via pull-ups)
//   2               GND (display CS, encoder C, all keys)
//   9         14    display SCL/SCK (SPI clock)
//   8         2     display SDA/MOSI (SPI data; also the SD card's DAT0,
//                   the SD slot stays unused)
//   7         15    display DC
//   6         13    encoder A (internal pull-up)
//   5         16    encoder B (internal pull-up)
//   4         36    encoder push switch (input only, 10k pull-up R37 on the board)
//   10        5     on/off key (10k pull-up R36 on the board)
//   3         4     LED ring of the on/off key (PWM): NPN BC547 base via 1k,
//                   LED from 5 V via 100 Ohm to the collector
//   EXT2-5    33    display backlight BLK (PWM)
//   -         34    on-board BUT1 starts pairing (service only, inside the
//                   case; the front has no pair key, use the menu)
//
// On/off key: 12 mm metal push button, momentary (not latching), LED ring
// with its own pins, 3 V LED without built-in resistor (green).
// Display CS is tied to GND, its RST to 3.3 V via 10k with 100 nF to GND
// (reset at power-up). GPIO 12, 17-19, 21-23, 25-27 belong to Ethernet;
// 35/39 sense power.
#pragma once

#include <cstdint>

namespace pins {
constexpr int kTftSck = 14;
constexpr int kTftMosi = 2;
constexpr int kTftDc = 15;
constexpr int kTftBacklight = 33;
constexpr int kEncoderA = 13;
constexpr int kEncoderB = 16;
constexpr int kEncoderSwitch = 36;
constexpr int kPowerButton = 5;
constexpr int kPairButton = 34;
constexpr int kRingLed = 4;
}  // namespace pins

namespace hw {
// Encoders with as many pulses as detents (e.g. 20/20, 15/15): 4 Gray
// transitions per detent. With half as many pulses as detents (12 pulses /
// 24 detents) use 2. If one click moves two entries, set 4; if it takes two
// clicks to move one entry, set 2.
constexpr std::uint8_t kEncoderTransitionsPerDetent = 4;
// Holding the knob this long means "back".
constexpr std::uint32_t kBackHoldMs = 800;
// LED ring at full: 0..255 PWM. Lower it if the ring dazzles next to monitors.
constexpr std::uint8_t kRingBrightness = 160;

// 1.9" ST7789 170 x 320. Modules without a CS pin (or CS tied to GND) need
// SPI mode 3; if the picture stays black, try SPI_MODE0.
constexpr std::uint8_t kTftSpiMode = 3;  // SPI_MODE3
constexpr std::uint32_t kTftSpiHz = 40000000;
// Landscape with the connector on the left: 1. Upside down: 3.
constexpr std::uint8_t kTftRotation = 1;
constexpr std::uint8_t kBacklightLevel = 200;  // 0..255
}  // namespace hw
