#include "pack_power.h"

#include <algorithm>

namespace tally {
namespace {

// Energy in joules between two capacitor voltages.
float energyJ(float fromMv, float toMv) {
  if (fromMv <= toMv) return 0.0f;
  const float a = fromMv / 1000.0f, b = toMv / 1000.0f;
  return 0.5f * PackPowerMonitor::kCapacitanceF * (a * a - b * b);
}

std::uint16_t clampSeconds(float s) {
  if (s <= 0.0f) return 0;
  return static_cast<std::uint16_t>(std::min(s, 65535.0f));
}

}  // namespace

void PackPowerMonitor::update(std::uint16_t usbMv, std::uint16_t capMv, std::uint32_t nowMs) {
  const bool present = usbMv >= kUsbPresentMv;
  if (present && (!usbPresent_ || !started_)) packSinceMs_ = nowMs;  // new pack
  usbPresent_ = present;
  capMv_ = capMv;
  started_ = true;
}

std::uint32_t PackPowerMonitor::packAgeMs(std::uint32_t nowMs) const {
  if (!started_ || !usbPresent_) return 0;
  return nowMs - packSinceMs_;
}

std::uint8_t PackPowerMonitor::packPercent(std::uint32_t nowMs, std::uint16_t packMinutes) const {
  if (!started_) return 255;
  if (!usbPresent_) return 0;
  if (packMinutes == 0) return 255;
  const std::uint64_t ageMs = packAgeMs(nowMs);
  const std::uint64_t runtimeMs = static_cast<std::uint64_t>(packMinutes) * 60000u;
  if (ageMs >= runtimeMs) return 0;
  return static_cast<std::uint8_t>(100 - (ageMs * 100) / runtimeMs);
}

std::uint16_t PackPowerMonitor::secondsUntilLedsOff() const {
  if (!onBuffer()) return 0;
  return clampSeconds(energyJ(capMv_, kLedsOffMv) / kLoadWithLedsW);
}

std::uint16_t PackPowerMonitor::secondsUntilSleep() const {
  if (!onBuffer()) return 0;
  const float withLeds = energyJ(capMv_, kLedsOffMv) / kLoadWithLedsW;
  const float radioOnly = energyJ(std::min<float>(capMv_, kLedsOffMv), kSleepMv) / kLoadRadioOnlyW;
  return clampSeconds(withLeds + radioOnly);
}

std::uint8_t PackPowerMonitor::frontBrightness(std::uint8_t configured) const {
  if (!onBuffer()) return configured;
  if (!ledsAllowed()) return 0;
  const std::uint8_t dimmed = configured / kBufferBrightnessDivider;
  return configured > 0 && dimmed == 0 ? 1 : dimmed;
}

}  // namespace tally
