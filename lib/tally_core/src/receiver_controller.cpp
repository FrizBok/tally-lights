#include "receiver_controller.h"

namespace tally {

constexpr std::uint8_t ReceiverController::kBrightnessLevels[3];
constexpr std::uint8_t ReceiverSettings::kNoDialPosition;

std::uint8_t batteryPercentFromMillivolts(std::uint16_t mv) {
  struct Point {
    std::uint16_t mv;
    std::uint8_t pct;
  };
  static const Point kCurve[] = {{3300, 0},  {3500, 5},  {3600, 15}, {3700, 30},
                                 {3800, 50}, {3900, 65}, {4000, 80}, {4100, 90}, {4200, 100}};
  if (mv <= kCurve[0].mv) return 0;
  for (std::size_t i = 1; i < sizeof kCurve / sizeof kCurve[0]; ++i) {
    if (mv <= kCurve[i].mv) {
      const Point a = kCurve[i - 1], b = kCurve[i];
      return static_cast<std::uint8_t>(a.pct + (mv - a.mv) * (b.pct - a.pct) / (b.mv - a.mv));
    }
  }
  return 100;
}

ReceiverController::ReceiverController(const ReceiverSettings& settings, const MacAddress& ownMac)
    : settings_(settings), mac_(ownMac) {}

void ReceiverController::onRadioFrame(const std::uint8_t* data, std::size_t len, std::int8_t rssi,
                                      std::uint32_t nowMs) {
  FrameHeader header;
  if (peekHeader(data, len, header) != DecodeResult::Ok) return;
  if (header.networkId == kPairingNetwork) {
    if (header.type == FrameType::PairOffer) {
      PairOfferFrame offer;
      if (decode(data, len, offer) == DecodeResult::Ok) pairing_.onOffer(offer, rssi, nowMs);
    } else if (header.type == FrameType::PairAccept) {
      PairAcceptFrame accept;
      if (decode(data, len, accept) == DecodeResult::Ok && pairing_.onAccept(accept, mac_, nowMs)) {
        const PairOfferFrame& station = pairing_.station();
        settings_.networkId = station.networkId;
        settings_.key = station.key;
        pairedChannel_ = station.channel;
        settingsChanged_ = true;
        link_ = LinkMonitor();
        haveFrame_ = false;
        identifying_ = true;  // blink white as confirmation
        identifyUntil_ = nowMs + kPairedBlinkMs;
        nextStatusMs_ = nowMs + 200;  // introduce ourselves soon
      }
    }
    return;
  }
  if (!paired() || header.networkId != settings_.networkId) return;

  if (header.type == FrameType::Tally) {
    TallyFrame frame;
    if (decode(data, len, settings_.networkId, frame, settings_.key) != DecodeResult::Ok) return;
    link_.onFrame(nowMs, frame.header.sequence);
    lastFrame_ = frame;
    haveFrame_ = true;
    rssi_ = rssi;
    if (frame.hasStamp) {
      haveEcho_ = true;
      echoStamp_ = frame.stamp;
      echoAtMs_ = nowMs;
    }
  } else if (header.type == FrameType::Command) {
    CommandFrame cmd;
    if (decode(data, len, settings_.networkId, cmd, settings_.key) != DecodeResult::Ok) return;
    if (cmd.targetMac == mac_) handleCommand(cmd, nowMs);
  }
}

void ReceiverController::handleCommand(const CommandFrame& cmd, std::uint32_t nowMs) {
  switch (cmd.command) {
    case CommandType::Identify:
      identifying_ = cmd.argument > 0;
      identifyUntil_ = nowMs + cmd.argument * 1000u;
      break;
    case CommandType::SetReceiverId:
      if ((isValidReceiverId(cmd.argument) || cmd.argument == kUnassignedReceiver) &&
          settings_.id != cmd.argument) {
        settings_.id = cmd.argument;
        settingsChanged_ = true;
        nextStatusMs_ = nowMs;  // confirm right away
      }
      break;
    case CommandType::SetBrightness:
      if (settings_.brightness != cmd.argument) {
        settings_.brightness = cmd.argument;
        settingsChanged_ = true;
        nextStatusMs_ = nowMs;
      }
      break;
    case CommandType::Unpair:
      settings_.networkId = kPairingNetwork;
      settings_.key = NetworkKey{};
      settingsChanged_ = true;
      haveFrame_ = false;
      link_ = LinkMonitor();
      break;
  }
}

void ReceiverController::onButton(bool pressed, std::uint32_t nowMs) {
  if (pressed && !pressed_) {
    pressed_ = true;
    pressStartMs_ = nowMs;
    longFired_ = false;
    pairFired_ = false;
  } else if (pressed && pressed_ && !longFired_ && nowMs - pressStartMs_ >= kLongPressMs) {
    longFired_ = true;
    if (!pairing_.active()) onLongPress(nowMs);
  } else if (pressed && pressed_ && !pairFired_ && nowMs - pressStartMs_ >= kPairHoldMs) {
    pairFired_ = true;
    selecting_ = false;  // the long press opened the number selection; drop it
    startPairing(nowMs);
  } else if (!pressed && pressed_) {
    pressed_ = false;
    if (!longFired_ && nowMs - pressStartMs_ <= kShortPressMaxMs) {
      if (pairing_.active()) {
        pairing_.cancel();  // short press stops the search
      } else {
        onShortPress(nowMs);
      }
    }
  }
  if (selecting_ && nowMs - lastInteractionMs_ > kSelectTimeoutMs) selecting_ = false;
}

void ReceiverController::onDial(std::uint8_t position, std::uint32_t nowMs) {
  if (!settings_.dialEnabled || position > 15) return;
  if (position != dialRaw_) {
    dialRaw_ = position;
    dialSinceMs_ = nowMs;
    return;
  }
  if (position == dialStable_ || nowMs - dialSinceMs_ < kDialSettleMs) return;
  dialStable_ = position;
  if (settings_.dialPosition == position) return;  // not turned since last applied
  settings_.dialPosition = position;
  settings_.id = static_cast<ReceiverId>(position + 1);
  selecting_ = false;
  settingsChanged_ = true;
  nextStatusMs_ = nowMs;  // tell the bridge right away
}

void ReceiverController::onShortPress(std::uint32_t nowMs) {
  lastInteractionMs_ = nowMs;
  if (selecting_) {
    candidate_ = candidate_ >= kMaxReceivers ? 1 : static_cast<ReceiverId>(candidate_ + 1);
    return;
  }
  // Cycle the front LED brightness.
  std::size_t next = 0;
  for (std::size_t i = 0; i < 3; ++i) {
    if (settings_.brightness < kBrightnessLevels[i]) {
      next = i;
      break;
    }
    next = 0;
  }
  settings_.brightness = kBrightnessLevels[next];
  settingsChanged_ = true;
}

void ReceiverController::onLongPress(std::uint32_t nowMs) {
  lastInteractionMs_ = nowMs;
  if (!selecting_) {
    selecting_ = true;
    candidate_ = isValidReceiverId(settings_.id) ? settings_.id : 1;
    return;
  }
  selecting_ = false;
  if (settings_.id != candidate_) {
    settings_.id = candidate_;
    settingsChanged_ = true;
    nextStatusMs_ = nowMs;
  }
}

void ReceiverController::poll(std::uint32_t nowMs) { pairing_.poll(nowMs); }

void ReceiverController::startPairing(std::uint32_t nowMs) {
  pairing_.start(nowMs);
  identifying_ = false;
}

void ReceiverController::setBattery(std::uint16_t millivolts, bool usbPower) {
  batteryMv_ = millivolts;
  usbPower_ = usbPower;
}

void ReceiverController::setPackPower(std::uint16_t usbMv, std::uint16_t capMv,
                                      std::uint32_t nowMs) {
  pack_.update(usbMv, capMv, nowMs);
  lastPowerMs_ = nowMs;
}

bool ReceiverController::usingPack() const { return settings_.powerMode == PowerMode::UsbPack; }

std::uint8_t ReceiverController::frontBrightness() const {
  return usingPack() ? pack_.frontBrightness(settings_.brightness) : settings_.brightness;
}

bool ReceiverController::shouldSleep() const { return usingPack() && pack_.shouldSleep(); }

IndicatorOutput ReceiverController::leds(std::uint32_t nowMs) const {
  IndicatorInput in;
  in.nowMs = nowMs;
  in.linkAlive = link_.linkAlive(nowMs);
  in.sourceConnected = haveFrame_ && lastFrame_.sourceConnected();
  in.state = haveFrame_ ? lastFrame_.stateFor(settings_.id) : TallyState::Off;
  in.identify = identifying_ && static_cast<std::int32_t>(identifyUntil_ - nowMs) > 0;
  in.frontShowsPreview = settings_.frontShowsPreview;
  IndicatorOutput out = indicatorFor(in);
  if (selecting_) out.front = color::kOff;  // never show tally while choosing
  if (pairing_.active()) {
    // Searching for a station: front dark, back white at 1 Hz.
    out.front = color::kOff;
    out.back = (nowMs % 1000) < 500 ? color::kWhite : color::kOff;
  }
  if (usingPack() && !pack_.ledsAllowed()) out.front = out.back = color::kOff;
  return out;
}

DisplayModel ReceiverController::display(std::uint32_t nowMs) const {
  DisplayModel d;
  d.id = selecting_ ? candidate_ : settings_.id;
  const PairingClient::State ps = pairing_.state();
  d.mode = pairing_.active() ? DisplayModel::Mode::Pairing
           : ps == PairingClient::State::Paired || ps == PairingClient::State::Failed
               ? DisplayModel::Mode::PairResult
           : selecting_              ? DisplayModel::Mode::SelectId
           : !paired()               ? DisplayModel::Mode::Unpaired
           : !link_.linkAlive(nowMs) ? DisplayModel::Mode::NoSignal
                                     : DisplayModel::Mode::Normal;
  d.pairState = ps;
  d.pairSecondsLeft = pairing_.secondsLeft(nowMs);
  if (ps == PairingClient::State::Joining || ps == PairingClient::State::Paired) {
    for (std::size_t i = 0; i <= kStationNameMax; ++i) d.stationName[i] = pairing_.station().name[i];
  }
  d.idBlink = selecting_ && (nowMs % 600) < 300;
  d.state = haveFrame_ ? lastFrame_.stateFor(settings_.id) : TallyState::Off;
  d.sourceConnected = haveFrame_ && lastFrame_.sourceConnected();
  d.bank = haveFrame_ ? lastFrame_.bank : 1;
  d.batteryPercent = batteryMv_ ? batteryPercentFromMillivolts(batteryMv_) : 255;
  d.usbPower = usbPower_;
  d.rssi = rssi_;
  d.brightness = settings_.brightness;
  d.powerMode = settings_.powerMode;
  if (settings_.dialEnabled && dialStable_ <= 15) {
    d.dialNumber = static_cast<ReceiverId>(dialStable_ + 1);
    d.dialDiffers = !selecting_ && settings_.id != d.dialNumber;
  }
  if (usingPack()) {
    d.onBuffer = pack_.onBuffer();
    d.ledsOff = !pack_.ledsAllowed();
    d.bufferSeconds = d.ledsOff ? pack_.secondsUntilSleep() : pack_.secondsUntilLedsOff();
    d.packMinutesUsed = pack_.packAgeMs(lastPowerMs_) / 60000u;
    d.batteryPercent = pack_.packPercent(lastPowerMs_, settings_.packMinutes);
    d.packLow = d.batteryPercent != 255 && d.batteryPercent <= 20;
    d.usbPower = !d.onBuffer;
  }
  return d;
}

std::size_t ReceiverController::pollStatus(std::uint32_t nowMs, std::uint8_t* out,
                                           std::size_t capacity) {
  if (!statusStarted_) {
    statusStarted_ = true;
    // Spread receivers over the interval so they don't all send at once.
    nextStatusMs_ = nowMs + (mac_[5] * 7u) % kStatusIntervalMs;
  }
  if (pairing_.active()) return pairing_.pollRequest(nowMs, mac_, settings_.id, out, capacity);
  if (!paired()) return 0;
  if (static_cast<std::int32_t>(nowMs - nextStatusMs_) < 0) return 0;
  nextStatusMs_ = nowMs + kStatusIntervalMs;

  StatusFrame s;
  s.header.networkId = settings_.networkId;
  s.header.sequence = ++statusSequence_;
  s.receiverId = settings_.id;
  s.batteryMillivolts = batteryMv_;
  s.batteryPercent = batteryMv_ ? batteryPercentFromMillivolts(batteryMv_) : 255;
  s.rssi = rssi_;
  s.flags = usbPower_ ? StatusFrame::kFlagUsbPower : 0;
  if (usingPack()) {
    s.batteryMillivolts = pack_.capMillivolts();
    s.batteryPercent = pack_.packPercent(nowMs, settings_.packMinutes);
    s.flags = StatusFrame::kFlagUsbPack;
    if (pack_.onBuffer()) {
      s.flags |= StatusFrame::kFlagOnBuffer;
      nextStatusMs_ = nowMs + kStatusIntervalMs / 2;  // report the buffer more often
    } else {
      s.flags |= StatusFrame::kFlagUsbPower;
    }
  }
  if (link_.lostFrames() != lostAtLastStatus_ || !link_.linkAlive(nowMs)) {
    s.flags |= StatusFrame::kFlagLinkLost;
  }
  lostAtLastStatus_ = link_.lostFrames();
  if (settings_.link == LinkMode::Wifi) s.flags |= StatusFrame::kFlagWifi;
  s.firmwareVersion = kFirmwareVersion;
  s.brightness = settings_.brightness;
  s.hasExtension = true;
  s.mac = mac_;
  if (haveEcho_) {
    s.hasEcho = true;
    s.echoStamp = echoStamp_;
    const std::uint32_t age = nowMs - echoAtMs_;
    s.echoAgeMs = static_cast<std::uint16_t>(age > 0xFFFF ? 0xFFFF : age);
  }
  return encode(s, out, capacity, settings_.key);
}

bool ReceiverController::wantsFullRadio(std::uint32_t nowMs) const {
  if (pairing_.active() || selecting_) return true;
  if (identifying_ && static_cast<std::int32_t>(identifyUntil_ - nowMs) > 0) return true;
  if (!paired() || !haveFrame_ || !link_.linkAlive(nowMs)) return true;
  const TallyState s = lastFrame_.stateFor(settings_.id);
  return s == TallyState::Program || s == TallyState::Preview;
}

}  // namespace tally
