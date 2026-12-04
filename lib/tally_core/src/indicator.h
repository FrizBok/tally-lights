// Decides what the receiver's LEDs show. Pure logic, the firmware only
// applies brightness and pushes the colors to the LEDs.
#pragma once

#include <cstdint>

#include "tally_types.h"

namespace tally {

struct Rgb {
  std::uint8_t r = 0, g = 0, b = 0;
  constexpr bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
  constexpr bool operator!=(const Rgb& o) const { return !(*this == o); }
};

namespace color {
constexpr Rgb kOff{0, 0, 0};
constexpr Rgb kRed{255, 0, 0};
constexpr Rgb kGreen{0, 255, 0};
constexpr Rgb kBlue{0, 0, 255};
constexpr Rgb kAmber{255, 120, 0};
constexpr Rgb kWhite{255, 255, 255};
}  // namespace color

struct IndicatorInput {
  TallyState state = TallyState::Off;
  bool linkAlive = false;        // tally frames arriving from the bridge
  bool sourceConnected = false;  // bridge is connected to the video mixer
  bool identify = false;         // bridge asked this receiver to blink
  bool frontShowsPreview = false;  // audience LED shows green on preview
  std::uint32_t nowMs = 0;
};

struct IndicatorOutput {
  Rgb front;  // audience / talent
  Rgb back;   // camera operator
};

// Rules, in priority order:
//  1. identify: both sides blink white at 4 Hz
//  2. no radio link: front off, back blinks blue at 2 Hz
//  3. bridge lost the mixer: front off, back blinks amber at 1 Hz
//  4. normal: program red, preview green (front only if enabled), off dark
// The front never shows a warning, so the audience is never confused and no
// stale red is shown on camera.
IndicatorOutput indicatorFor(const IndicatorInput& in);

}  // namespace tally
