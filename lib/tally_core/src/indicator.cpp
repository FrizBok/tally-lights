#include "indicator.h"

namespace tally {
namespace {

// True during the first half of each period.
bool blinkOn(std::uint32_t nowMs, std::uint32_t periodMs) {
  return (nowMs % periodMs) < periodMs / 2;
}

}  // namespace

IndicatorOutput indicatorFor(const IndicatorInput& in) {
  IndicatorOutput out;
  if (in.identify) {
    const Rgb c = blinkOn(in.nowMs, 250) ? color::kWhite : color::kOff;
    out.front = c;
    out.back = c;
    return out;
  }
  if (!in.linkAlive) {
    out.back = blinkOn(in.nowMs, 500) ? color::kBlue : color::kOff;
    return out;
  }
  if (!in.sourceConnected) {
    out.back = blinkOn(in.nowMs, 1000) ? color::kAmber : color::kOff;
    return out;
  }
  switch (in.state) {
    case TallyState::Program:
      out.front = color::kRed;
      out.back = color::kRed;
      break;
    case TallyState::Preview:
      out.front = in.frontShowsPreview ? color::kGreen : color::kOff;
      out.back = color::kGreen;
      break;
    case TallyState::Off:
      break;
  }
  return out;
}

}  // namespace tally
