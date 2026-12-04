// Receiver logic without hardware: radio frames in, button presses in,
// battery voltage in; LED colours, display content and status frames out.
// The firmware only moves bytes and pixels.
#pragma once

#include <cstdint>

#include "indicator.h"
#include "link_timing.h"
#include "radio_protocol.h"
#include "receiver_registry.h"
#include "version.h"

namespace tally {

struct ReceiverSettings {
  ReceiverId id = kUnassignedReceiver;
  std::uint8_t brightness = 96;  // front LED, 0..255
  bool frontShowsPreview = false;
  std::uint16_t networkId = 1;
};

// Li-ion cell voltage to charge percent (rough, at low load).
std::uint8_t batteryPercentFromMillivolts(std::uint16_t mv);

struct DisplayModel {
  enum class Mode : std::uint8_t { Normal, SelectId, NoSignal };
  Mode mode = Mode::Normal;
  ReceiverId id = kUnassignedReceiver;  // number shown large (0 = "--")
  bool idBlink = false;                 // SelectId: number blinks
  TallyState state = TallyState::Off;
  bool sourceConnected = false;
  std::uint8_t batteryPercent = 255;
  bool usbPower = false;
  std::int8_t rssi = 0;
  std::uint8_t brightness = 0;
};

class ReceiverController {
 public:
  static constexpr std::uint32_t kShortPressMaxMs = 700;
  static constexpr std::uint32_t kLongPressMs = 1500;
  static constexpr std::uint32_t kSelectTimeoutMs = 10000;
  static constexpr std::uint32_t kStatusIntervalMs = 2000;
  static constexpr std::uint8_t kBrightnessLevels[3] = {32, 96, 255};

  ReceiverController(const ReceiverSettings& settings, const MacAddress& ownMac);

  void onRadioFrame(const std::uint8_t* data, std::size_t len, std::int8_t rssi,
                    std::uint32_t nowMs);
  // Call every loop with the debounced button state.
  void onButton(bool pressed, std::uint32_t nowMs);
  void setBattery(std::uint16_t millivolts, bool usbPower);

  IndicatorOutput leds(std::uint32_t nowMs) const;
  DisplayModel display(std::uint32_t nowMs) const;

  // Writes a status frame into `out` when one is due, returns its size or 0.
  std::size_t pollStatus(std::uint32_t nowMs, std::uint8_t* out, std::size_t capacity);

  // True once after the settings changed and should be saved to flash.
  bool takeSettingsChanged() {
    const bool c = settingsChanged_;
    settingsChanged_ = false;
    return c;
  }
  const ReceiverSettings& settings() const { return settings_; }
  const LinkMonitor& link() const { return link_; }

 private:
  void handleCommand(const CommandFrame& cmd, std::uint32_t nowMs);
  void onShortPress(std::uint32_t nowMs);
  void onLongPress(std::uint32_t nowMs);

  ReceiverSettings settings_;
  MacAddress mac_;
  LinkMonitor link_;
  TallyFrame lastFrame_;
  bool haveFrame_ = false;
  std::int8_t rssi_ = 0;
  std::uint16_t batteryMv_ = 0;
  bool usbPower_ = false;
  std::uint32_t identifyUntil_ = 0;
  bool identifying_ = false;
  bool settingsChanged_ = false;

  bool selecting_ = false;
  ReceiverId candidate_ = 1;
  std::uint32_t lastInteractionMs_ = 0;

  bool pressed_ = false;
  std::uint32_t pressStartMs_ = 0;
  bool longFired_ = false;

  bool statusStarted_ = false;
  std::uint32_t nextStatusMs_ = 0;
  std::uint16_t statusSequence_ = 0;
  std::uint32_t lostAtLastStatus_ = 0;
};

}  // namespace tally
