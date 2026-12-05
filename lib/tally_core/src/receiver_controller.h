// Receiver logic without hardware: radio frames in, button presses in,
// battery voltage in; LED colours, display content and status frames out.
// The firmware only moves bytes and pixels.
#pragma once

#include <cstdint>

#include "indicator.h"
#include "link_timing.h"
#include "pack_power.h"
#include "pairing.h"
#include "radio_protocol.h"
#include "receiver_registry.h"
#include "version.h"

namespace tally {

// How the receiver gets its tally: from a station over ESP-NOW, or from the
// PC hub over a normal Wi-Fi network (UDP). Same frames either way.
enum class LinkMode : std::uint8_t { EspNow = 0, Wifi = 1 };

struct ReceiverSettings {
  ReceiverId id = kUnassignedReceiver;
  std::uint8_t brightness = 96;  // front LED, 0..255
  bool frontShowsPreview = false;
  // Station this receiver belongs to; 0 = not paired (listens to nothing).
  std::uint16_t networkId = kPairingNetwork;
  NetworkKey key{};
  PowerMode powerMode = PowerMode::Battery;
  std::uint16_t packMinutes = 300;  // expected runtime of one AA pack
  // 16-position hex rotary switch for the number (position 0..15 = number 1..16).
  bool dialEnabled = true;
  std::uint8_t dialPosition = kNoDialPosition;  // last position applied to `id`
  LinkMode link = LinkMode::EspNow;
  static constexpr std::uint8_t kNoDialPosition = 0xFF;
};

// Li-ion cell voltage to charge percent (rough, at low load).
std::uint8_t batteryPercentFromMillivolts(std::uint16_t mv);

struct DisplayModel {
  enum class Mode : std::uint8_t { Normal, SelectId, NoSignal, Unpaired, Pairing, PairResult };
  Mode mode = Mode::Normal;
  ReceiverId id = kUnassignedReceiver;  // slot 1..16 (0 = "--")
  std::uint8_t bank = 1;                // of the station: show cameraNumber(bank, id)
  bool idBlink = false;                 // SelectId: number blinks
  TallyState state = TallyState::Off;
  bool sourceConnected = false;
  std::uint8_t batteryPercent = 255;
  bool usbPower = false;
  std::int8_t rssi = 0;
  std::uint8_t brightness = 0;
  // Variant B only.
  PowerMode powerMode = PowerMode::Battery;
  bool onBuffer = false;
  bool ledsOff = false;              // buffer too low for the LEDs
  std::uint16_t bufferSeconds = 0;   // until LEDs off, or until sleep once they are
  std::uint32_t packMinutesUsed = 0;
  bool packLow = false;              // 20 % or less of the expected runtime left
  // Number dial: the number was changed from the bridge and no longer
  // matches the switch; dialNumber is what the switch says.
  bool dialDiffers = false;
  ReceiverId dialNumber = kUnassignedReceiver;
  // Pairing and PairResult.
  PairingClient::State pairState = PairingClient::State::Idle;
  std::uint32_t pairSecondsLeft = 0;
  char stationName[kStationNameMax + 1] = {};  // chosen or joined station
};

class ReceiverController {
 public:
  static constexpr std::uint32_t kShortPressMaxMs = 700;
  static constexpr std::uint32_t kLongPressMs = 1500;
  // Holding the button this long starts pairing (passes through the number
  // selection at kLongPressMs, which is then cancelled).
  static constexpr std::uint32_t kPairHoldMs = 5000;
  static constexpr std::uint32_t kPairedBlinkMs = 2000;
  static constexpr std::uint32_t kSelectTimeoutMs = 10000;
  static constexpr std::uint32_t kStatusIntervalMs = 2000;
  static constexpr std::uint8_t kBrightnessLevels[3] = {32, 96, 255};
  // A hex switch passes through other codes while it turns; a position
  // counts once it has been read unchanged for this long.
  static constexpr std::uint32_t kDialSettleMs = 300;

  ReceiverController(const ReceiverSettings& settings, const MacAddress& ownMac);

  void onRadioFrame(const std::uint8_t* data, std::size_t len, std::int8_t rssi,
                    std::uint32_t nowMs);
  // Call every loop with the debounced button state.
  void onButton(bool pressed, std::uint32_t nowMs);
  // Call every loop with the raw switch code (0..15). A new position sets the
  // number to position + 1. At power-up the number is only taken from the
  // switch if the switch was turned since it was last applied, so a number
  // given from the bridge stays until someone turns the switch.
  void onDial(std::uint8_t position, std::uint32_t nowMs);
  // Settled switch position, or ReceiverSettings::kNoDialPosition.
  std::uint8_t dialPosition() const { return dialStable_; }
  // Call every loop: advances pairing.
  void poll(std::uint32_t nowMs);
  void startPairing(std::uint32_t nowMs);
  bool pairingActive() const { return pairing_.active(); }
  // Channel the radio must use while pairing, else 0 (normal channel search).
  std::uint8_t pairingChannel(std::uint32_t nowMs) const { return pairing_.channel(nowMs); }
  // Once after pairing succeeded: the station's channel, else 0.
  std::uint8_t takePairedChannel() {
    const std::uint8_t c = pairedChannel_;
    pairedChannel_ = 0;
    return c;
  }
  bool paired() const { return settings_.networkId != kPairingNetwork; }

  // Wi-Fi power saving: true while a delay would matter (own camera on
  // Preview or Program, link lost, pairing, identify, number selection).
  // Otherwise the radio may sleep between beacons (up to ~100 ms late).
  bool wantsFullRadio(std::uint32_t nowMs) const;

  void setBattery(std::uint16_t millivolts, bool usbPower);
  // Variant B: measured USB input and supercap voltage.
  void setPackPower(std::uint16_t usbMv, std::uint16_t capMv, std::uint32_t nowMs);
  // Front brightness after power limits; the firmware applies this one.
  std::uint8_t frontBrightness() const;
  // Variant B: buffer nearly empty, go to deep sleep until USB returns.
  bool shouldSleep() const;
  const PackPowerMonitor& packPower() const { return pack_; }

  IndicatorOutput leds(std::uint32_t nowMs) const;
  DisplayModel display(std::uint32_t nowMs) const;

  // Writes a status frame (or, while pairing, a pair request) into `out` when
  // one is due, returns its size or 0.
  std::size_t pollStatus(std::uint32_t nowMs, std::uint8_t* out, std::size_t capacity);

  // True once after the settings changed and should be saved to flash.
  // Held back while running on the supercap buffer.
  bool takeSettingsChanged() {
    if (!settingsChanged_ || !flashWritesAllowed()) return false;
    settingsChanged_ = false;
    return true;
  }
  bool flashWritesAllowed() const {
    return settings_.powerMode != PowerMode::UsbPack || pack_.flashWritesAllowed();
  }
  const ReceiverSettings& settings() const { return settings_; }
  const LinkMonitor& link() const { return link_; }

 private:
  void handleCommand(const CommandFrame& cmd, std::uint32_t nowMs);
  bool usingPack() const;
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
  PackPowerMonitor pack_;
  std::uint32_t lastPowerMs_ = 0;
  std::uint32_t identifyUntil_ = 0;
  bool identifying_ = false;
  bool settingsChanged_ = false;

  bool selecting_ = false;
  ReceiverId candidate_ = 1;
  std::uint32_t lastInteractionMs_ = 0;

  std::uint8_t dialRaw_ = ReceiverSettings::kNoDialPosition;
  std::uint8_t dialStable_ = ReceiverSettings::kNoDialPosition;
  std::uint32_t dialSinceMs_ = 0;

  bool pressed_ = false;
  std::uint32_t pressStartMs_ = 0;
  bool longFired_ = false;
  bool pairFired_ = false;

  PairingClient pairing_;
  std::uint8_t pairedChannel_ = 0;

  bool haveEcho_ = false;
  std::uint16_t echoStamp_ = 0;
  std::uint32_t echoAtMs_ = 0;

  bool statusStarted_ = false;
  std::uint32_t nextStatusMs_ = 0;
  std::uint16_t statusSequence_ = 0;
  std::uint32_t lostAtLastStatus_ = 0;
};

}  // namespace tally
