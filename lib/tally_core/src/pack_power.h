// Receiver variant B: no built-in cell, powered over USB-C from a swappable
// 2 x AA pack, with a 5 F supercapacitor that bridges the swap.
// This class turns two measured voltages (USB input, supercap) into what the
// firmware needs: are we on the buffer, how long does it last, how old is
// the pack, how bright may the LEDs be, may we write flash.
// See docs/receiver-usb.md for the circuit.
#pragma once

#include <cstdint>

namespace tally {

enum class PowerMode : std::uint8_t {
  Battery = 0,  // variant A: 18650 cell with charger
  UsbPack = 1,  // variant B: USB-C pack + supercap buffer
};

class PackPowerMonitor {
 public:
  static constexpr std::uint16_t kUsbPresentMv = 4300;  // below: pack pulled
  static constexpr std::uint16_t kCapFullMv = 4800;     // charger target
  static constexpr std::uint16_t kLedsOffMv = 3800;     // WS2812 unreliable below
  static constexpr std::uint16_t kSleepMv = 2000;       // deep sleep until USB returns
  static constexpr std::uint8_t kBufferBrightnessDivider = 3;
  // Assumed load on the buffer (estimate, to be measured on hardware).
  static constexpr float kCapacitanceF = 5.0f;
  static constexpr float kLoadWithLedsW = 0.6f;  // dimmed front ring + ESP32
  static constexpr float kLoadRadioOnlyW = 0.4f;

  // Call about once a second with the measured voltages.
  void update(std::uint16_t usbMv, std::uint16_t capMv, std::uint32_t nowMs);

  bool onBuffer() const { return started_ && !usbPresent_; }
  std::uint16_t capMillivolts() const { return capMv_; }

  // Time since the current pack was plugged in (0 while on the buffer).
  std::uint32_t packAgeMs(std::uint32_t nowMs) const;
  // Remaining pack charge estimated from its age and the expected runtime.
  std::uint8_t packPercent(std::uint32_t nowMs, std::uint16_t packMinutes) const;

  // Estimated seconds until the LEDs go dark / until deep sleep.
  std::uint16_t secondsUntilLedsOff() const;
  std::uint16_t secondsUntilSleep() const;

  // Front LED brightness after power limits (0 = LEDs must stay dark).
  std::uint8_t frontBrightness(std::uint8_t configured) const;
  bool ledsAllowed() const { return !onBuffer() || capMv_ >= kLedsOffMv; }
  // Never write flash on the buffer: a brownout mid-write corrupts NVS.
  bool flashWritesAllowed() const { return !onBuffer(); }
  bool shouldSleep() const { return onBuffer() && capMv_ < kSleepMv; }

 private:
  bool started_ = false;
  bool usbPresent_ = false;
  std::uint16_t capMv_ = 0;
  std::uint32_t packSinceMs_ = 0;
};

}  // namespace tally
