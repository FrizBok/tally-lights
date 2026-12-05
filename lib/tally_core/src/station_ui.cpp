#include "station_ui.h"

#include <algorithm>
#include <cstdio>

namespace tally {

namespace {

enum MenuItem { kMenuPairing, kMenuCameras, kMenuSource, kMenuBrightness, kMenuChannel, kMenuBank,
                kMenuInfo, kMenuBack, kMenuCount };
const char* const kMenuItems[] = {"Pairing", "Kameras", "Quelle", "Helligkeit alle", "Funkkanal",
                                  "Bank", "Info", "Zurueck"};
const SourceType kSourceTypes[] = {SourceType::Atem, SourceType::Obs, SourceType::Vmix,
                                   SourceType::None};
constexpr int kSourceTypeCount = 4;
const char* const kCameraItems[] = {"Identifizieren", "Entkoppeln", "Zurueck"};
constexpr int kCameraCount = 3;
const char* const kConfirmItems[] = {"Nein", "Ja, entkoppeln"};
constexpr int kConfirmCount = 2;

std::string camName(std::uint8_t bank, ReceiverId id) {
  return isValidReceiverId(id) ? "Kam " + std::to_string(cameraNumber(bank, id)) : std::string("Kam --");
}

// "1-16", "17-32", ...
std::string bankRange(int bank) {
  return std::to_string(cameraNumber(static_cast<std::uint8_t>(bank), 1)) + "-" +
         std::to_string(cameraNumber(static_cast<std::uint8_t>(bank), kMaxReceivers));
}

TallyState stateOf(const StationView& v, ReceiverId id) {
  return isValidReceiverId(id) && id <= kStationGridSlots ? v.tally[id - 1] : TallyState::Off;
}

std::string mmss(std::uint32_t seconds) {
  char buf[24];
  std::snprintf(buf, sizeof buf, "%lu:%02lu", static_cast<unsigned long>(seconds / 60),
                static_cast<unsigned long>(seconds % 60));
  return buf;
}

StationAction action(StationActionType type, const MacAddress& mac = MacAddress{},
                     std::uint8_t value = 0) {
  StationAction a;
  a.type = type;
  a.mac = mac;
  a.value = value;
  return a;
}

}  // namespace

const char* sourceLabel(SourceType t) {
  switch (t) {
    case SourceType::Atem: return "ATEM";
    case SourceType::Obs: return "OBS";
    case SourceType::Vmix: return "vMix";
    case SourceType::None: break;
  }
  return "keine";
}

bool parseIpv4(const std::string& text, std::array<int, 4>& out) {
  std::array<int, 4> v{};
  std::size_t pos = 0;
  for (int i = 0; i < 4; ++i) {
    if (pos >= text.size() || text[pos] < '0' || text[pos] > '9') return false;
    int n = 0, digits = 0;
    while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
      n = n * 10 + (text[pos++] - '0');
      if (++digits > 3) return false;
    }
    if (n > 255) return false;
    v[i] = n;
    if (i < 3) {
      if (pos >= text.size() || text[pos] != '.') return false;
      ++pos;
    }
  }
  if (pos != text.size()) return false;
  out = v;
  return true;
}

std::string cameraLine(const StationReceiver& r, TallyState state, std::uint8_t bank) {
  char buf[48];
  const char* st = !r.online                        ? "weg"
                   : state == TallyState::Program  ? "PGM"
                   : state == TallyState::Preview  ? "PVW"
                                                   : "   ";
  char batt[8] = "  ?";
  if (r.onBuffer) {
    std::snprintf(batt, sizeof batt, "PUF");
  } else if (r.batteryPercent <= 100) {
    std::snprintf(batt, sizeof batt, "%u%%", r.batteryPercent);
  }
  std::snprintf(buf, sizeof buf, "%2s %s %4s %4d", isValidReceiverId(r.id) ? std::to_string(cameraNumber(bank, r.id)).c_str() : "--",
                st, batt, r.online ? r.rssi : 0);
  return buf;
}

void StationUi::go(Page p, int cursor) {
  page_ = p;
  cursor_ = cursor;
}

std::vector<const StationReceiver*> StationUi::cameraList(const StationView& view) const {
  std::vector<const StationReceiver*> list;
  for (const auto& r : view.receivers) list.push_back(&r);
  std::stable_sort(list.begin(), list.end(), [](const StationReceiver* a, const StationReceiver* b) {
    const int ka = isValidReceiverId(a->id) ? a->id : 1000;
    const int kb = isValidReceiverId(b->id) ? b->id : 1000;
    if (ka != kb) return ka < kb;
    return a->online && !b->online;
  });
  return list;
}

const StationReceiver* StationUi::currentCamera(const StationView& view) const {
  for (const auto& r : view.receivers) {
    if (r.mac == camera_) return &r;
  }
  return nullptr;
}

int StationUi::itemCount(const StationView& view) const {
  switch (page_) {
    case Page::Menu: return kMenuCount;
    case Page::SourceType: return kSourceTypeCount;
    case Page::Cameras: return static_cast<int>(view.receivers.size()) + 1;  // + Zurueck
    case Page::Camera: return kCameraCount;
    case Page::ConfirmUnpair: return kConfirmCount;
    default: return 0;
  }
}

void StationUi::onTurn(int steps, const StationView& view, std::uint32_t nowMs) {
  lastInputMs_ = nowMs;
  switch (page_) {
    case Page::Home:
      go(Page::Cameras);
      return;
    case Page::Brightness:
      brightnessPercent_ = std::max(0, std::min(100, brightnessPercent_ + steps * 10));
      return;
    case Page::Channel:
      channel_ = std::max(1, std::min(13, channel_ + steps));
      return;
    case Page::Bank:
      bank_ = std::max(0, std::min(static_cast<int>(kMaxBanks), bank_ + steps));
      return;
    case Page::SourceAddress: {
      // Wraps around so 0 and 255 are one click apart.
      int v = (address_[octet_] + steps) % 256;
      if (v < 0) v += 256;
      address_[octet_] = v;
      return;
    }
    case Page::Info:
    case Page::Pairing:
      return;
    default: {
      const int n = itemCount(view);
      if (n > 0) cursor_ = std::max(0, std::min(n - 1, cursor_ + steps));
      return;
    }
  }
}

void StationUi::onClick(const StationView& view, std::uint32_t nowMs) {
  lastInputMs_ = nowMs;
  switch (page_) {
    case Page::Home:
      go(Page::Menu);
      return;
    case Page::Menu:
      switch (cursor_) {
        case kMenuPairing:
          if (view.pairingSeconds == 0) actions_.push_back(action(StationActionType::StartPairing));
          go(Page::Pairing);
          return;
        case kMenuCameras: go(Page::Cameras); return;
        case kMenuSource: {
          int current = 0;
          for (int i = 0; i < kSourceTypeCount; ++i) {
            if (kSourceTypes[i] == view.sourceType) current = i;
          }
          go(Page::SourceType, current);
          return;
        }
        case kMenuBrightness: {
          // Start from what the online receivers use now.
          int sum = 0, n = 0;
          for (const auto& r : view.receivers) {
            if (r.online) {
              sum += r.brightness;
              ++n;
            }
          }
          if (n > 0) brightnessPercent_ = ((sum / n) * 100 / 255 + 5) / 10 * 10;
          go(Page::Brightness);
          return;
        }
        case kMenuChannel:
          channel_ = view.channel;
          go(Page::Channel);
          return;
        case kMenuBank:
          bank_ = view.bankAuto ? 0 : view.bank;
          go(Page::Bank);
          return;
        case kMenuInfo: go(Page::Info); return;
        default: go(Page::Home); return;
      }
    case Page::SourceType:
      sourceType_ = kSourceTypes[cursor_];
      if (sourceType_ == SourceType::None) {
        actions_.push_back(action(StationActionType::SetSource));  // source None
        go(Page::Menu, kMenuSource);
        return;
      }
      if (!parseIpv4(view.sourceHost, address_)) address_ = {{192, 168, 10, 240}};
      octet_ = 0;
      go(Page::SourceAddress);
      return;
    case Page::SourceAddress: {
      if (octet_ < 3) {
        ++octet_;
        return;
      }
      StationAction a = action(StationActionType::SetSource);
      a.source = sourceType_;
      a.text = std::to_string(address_[0]) + "." + std::to_string(address_[1]) + "." +
               std::to_string(address_[2]) + "." + std::to_string(address_[3]);
      actions_.push_back(a);
      go(Page::Menu, kMenuSource);
      return;
    }
    case Page::Cameras: {
      const auto list = cameraList(view);
      if (cursor_ >= static_cast<int>(list.size())) {
        go(Page::Home);
        return;
      }
      camera_ = list[cursor_]->mac;
      go(Page::Camera);
      return;
    }
    case Page::Camera:
      if (cursor_ == 0) {
        actions_.push_back(action(StationActionType::Identify, camera_));
      } else if (cursor_ == 1) {
        go(Page::ConfirmUnpair);
      } else {
        go(Page::Cameras);
      }
      return;
    case Page::ConfirmUnpair:
      if (cursor_ == 1) {
        actions_.push_back(action(StationActionType::Unpair, camera_));
        go(Page::Cameras);
      } else {
        go(Page::Camera, 1);
      }
      return;
    case Page::Brightness:
      actions_.push_back(action(StationActionType::SetBrightnessAll, MacAddress{},
                                static_cast<std::uint8_t>(brightnessPercent_ * 255 / 100)));
      go(Page::Menu, kMenuBrightness);
      return;
    case Page::Channel:
      if (channel_ != view.channel) {
        actions_.push_back(
            action(StationActionType::SetChannel, MacAddress{}, static_cast<std::uint8_t>(channel_)));
      }
      go(Page::Menu, kMenuChannel);
      return;
    case Page::Bank:
      if (bank_ != (view.bankAuto ? 0 : view.bank)) {
        actions_.push_back(action(StationActionType::SetBank, MacAddress{}, static_cast<std::uint8_t>(bank_)));
      }
      go(Page::Menu, kMenuBank);
      return;
    case Page::Info:
      go(Page::Menu, kMenuInfo);
      return;
    case Page::Pairing:
      if (view.pairingSeconds > 0) actions_.push_back(action(StationActionType::StopPairing));
      go(Page::Home);
      return;
  }
}

void StationUi::onHomeKey(std::uint32_t nowMs) {
  lastInputMs_ = nowMs;
  go(Page::Home);
}

void StationUi::onBack(std::uint32_t nowMs) {
  lastInputMs_ = nowMs;
  switch (page_) {
    case Page::Home: return;
    case Page::Menu: go(Page::Home); return;
    case Page::Cameras: go(Page::Home); return;
    case Page::Camera: go(Page::Cameras); return;
    case Page::ConfirmUnpair: go(Page::Camera, 1); return;
    case Page::Brightness: go(Page::Menu, kMenuBrightness); return;
    case Page::Channel: go(Page::Menu, kMenuChannel); return;
    case Page::Bank: go(Page::Menu, kMenuBank); return;
    case Page::Info: go(Page::Menu, kMenuInfo); return;
    case Page::SourceType: go(Page::Menu, kMenuSource); return;
    case Page::SourceAddress:
      // Back one digit group, or back to the type from the first one.
      if (octet_ > 0) {
        --octet_;
      } else {
        go(Page::SourceType);
      }
      return;
    case Page::Pairing: go(Page::Home); return;  // window stays open
  }
}

void StationUi::onPairButton(const StationView& view, std::uint32_t nowMs) {
  lastInputMs_ = nowMs;
  if (view.pairingSeconds > 0) {
    actions_.push_back(action(StationActionType::StopPairing));
    go(Page::Home);
  } else {
    actions_.push_back(action(StationActionType::StartPairing));
    go(Page::Pairing);
  }
}

void StationUi::poll(const StationView& view, std::uint32_t nowMs) {
  if (page_ == Page::Home) return;
  // The pairing page stays while the window is open.
  if (page_ == Page::Pairing && view.pairingSeconds > 0) return;
  if (nowMs - lastInputMs_ >= kIdleMs) go(Page::Home);
}

std::vector<StationAction> StationUi::takeActions() {
  std::vector<StationAction> out;
  out.swap(actions_);
  return out;
}

std::string StationUi::homeFooter(const StationView& view, bool& alert) const {
  alert = true;
  if (view.pairingSeconds > 0) {
    alert = false;
    return "Pairing " + mmss(view.pairingSeconds);
  }
  if (!view.radioOk) return "FUNK FEHLER";
  if (view.bankConflict) return "Bank " + std::to_string(view.bank) + " doppelt!";
  for (const auto& r : view.receivers) {
    if (r.online && r.onBuffer) return camName(view.bank, r.id) + ": Pack tauschen!";
  }
  for (const auto& r : view.receivers) {
    if (r.online && r.duplicate) return camName(view.bank, r.id) + " doppelt!";
  }
  for (const auto& r : view.receivers) {
    if (!r.online && isValidReceiverId(r.id)) return camName(view.bank, r.id) + " offline";
  }
  for (const auto& r : view.receivers) {
    if (r.online && r.batteryPercent <= kBatteryWarnPercent) {
      return camName(view.bank, r.id) + " Akku " + std::to_string(r.batteryPercent) + "%";
    }
  }
  if (view.sourceName != "keine" && !view.sourceConnected) return view.sourceName + " getrennt";
  alert = false;
  return view.stationName + "  " + view.ip;
}

Screen StationUi::screen(const StationView& view, std::uint32_t nowMs) const {
  (void)nowMs;
  Screen s;
  switch (page_) {
    case Page::Home: {
      s.kind = Screen::Kind::Home;
      s.title = view.sourceName + (view.sourceConnected ? " ok" : " --") + "  K" +
                std::to_string(view.channel);
      if (view.bank != 1 || view.groupSize > 1) s.title += "  B" + std::to_string(view.bank);
      s.footer = homeFooter(view, s.footerAlert);
      return s;
    }
    case Page::Menu:
      s.kind = Screen::Kind::List;
      s.title = "Menue";
      for (int i = 0; i < kMenuCount; ++i) s.lines.push_back(kMenuItems[i]);
      s.lines[kMenuPairing] =
          view.pairingSeconds > 0 ? "Pairing " + mmss(view.pairingSeconds) : "Pairing starten";
      s.lines[kMenuSource] = std::string("Quelle: ") + sourceLabel(view.sourceType);
      s.lines[kMenuBank] = "Bank " + bankRange(view.bank) + (view.bankAuto ? " auto" : "");
      s.selected = cursor_;
      return s;
    case Page::Cameras: {
      s.kind = Screen::Kind::List;
      s.title = "Kameras (" + std::to_string(view.receivers.size()) + ")";
      for (const StationReceiver* r : cameraList(view)) {
        s.lines.push_back(cameraLine(*r, stateOf(view, r->id), view.bank));
      }
      s.lines.push_back("Zurueck");
      s.selected = std::min(cursor_, static_cast<int>(s.lines.size()) - 1);
      return s;
    }
    case Page::Camera:
    case Page::ConfirmUnpair: {
      s.kind = Screen::Kind::List;
      const StationReceiver* r = currentCamera(view);
      s.title = r ? camName(view.bank, r->id) + (r->online ? "" : " (weg)") : std::string("Kamera");
      if (page_ == Page::Camera) {
        for (int i = 0; i < kCameraCount; ++i) s.lines.push_back(kCameraItems[i]);
      } else {
        s.title += " entkoppeln?";
        for (int i = 0; i < kConfirmCount; ++i) s.lines.push_back(kConfirmItems[i]);
      }
      s.selected = cursor_;
      return s;
    }
    case Page::Brightness:
      s.kind = Screen::Kind::Value;
      s.title = "Helligkeit alle";
      s.value = std::to_string(brightnessPercent_) + " %";
      s.hint = "Klick = setzen";
      return s;
    case Page::Channel:
      s.kind = Screen::Kind::Value;
      s.title = "Funkkanal";
      s.value = std::to_string(channel_);
      s.hint = channel_ == view.channel ? "aktuell" : "Klick = wechseln";
      return s;
    case Page::Bank:
      s.kind = Screen::Kind::Value;
      s.title = "Bank";
      s.value = bank_ == 0 ? "Auto" : "Kam " + bankRange(bank_);
      s.hint = bank_ == (view.bankAuto ? 0 : view.bank) ? "aktuell" : "Klick = setzen";
      return s;
    case Page::SourceType:
      s.kind = Screen::Kind::List;
      s.title = "Quelle";
      for (int i = 0; i < kSourceTypeCount; ++i) {
        s.lines.push_back(std::string(kSourceTypes[i] == view.sourceType ? "* " : "  ") +
                          sourceLabel(kSourceTypes[i]));
      }
      s.selected = cursor_;
      return s;
    case Page::SourceAddress: {
      s.kind = Screen::Kind::Value;
      s.title = std::string(sourceLabel(sourceType_)) + " Adresse";
      // The group being edited in brackets: 192.168.[10].240
      for (int i = 0; i < 4; ++i) {
        if (i) s.value += ".";
        s.value += i == octet_ ? "[" + std::to_string(address_[i]) + "]" : std::to_string(address_[i]);
      }
      s.hint = octet_ < 3 ? "Klick = weiter" : "Klick = verbinden";
      return s;
    }
    case Page::Info:
      s.kind = Screen::Kind::Text;
      s.title = "Info";
      s.lines = {"Name  " + view.stationName, "IP    " + view.ip,
                 "Netz  " + std::to_string(view.networkId) + "  Kanal " + std::to_string(view.channel),
                 "Bank  " + bankRange(view.bank) + (view.bankAuto ? " auto" : "") +
                     (view.groupSize > 1 ? "  Verbund " + std::to_string(view.groupSize) : ""),
                 "Quelle " + view.sourceName + (view.sourceConnected ? " ok" : " getrennt"),
                 "Firmware " + view.firmware};
      return s;
    case Page::Pairing: {
      s.kind = Screen::Kind::Text;
      if (view.pairingSeconds > 0) {
        s.title = "Pairing " + mmss(view.pairingSeconds);
        s.lines.push_back("Am Empfaenger den");
        s.lines.push_back("Knopf 5 s halten");
        // Newest pairings first, as many as fit.
        for (auto it = view.paired.rbegin(); it != view.paired.rend() && s.lines.size() < 5; ++it) {
          s.lines.push_back(camName(view.bank, it->receiverId) + " gekoppelt");
        }
        s.hint = "Klick = beenden";
      } else {
        s.title = "Pairing beendet";
        s.lines.push_back(std::to_string(view.paired.size()) + " Empfaenger gekoppelt");
        s.hint = "Klick = zurueck";
      }
      return s;
    }
  }
  return s;
}

PowerKey::Event PowerKey::update(bool pressed, std::uint32_t nowMs) {
  if (pressed && !pressed_) {
    pressed_ = true;
    pressedAtMs_ = nowMs;
    consumed_ = false;
    if (standby_) {
      standby_ = false;
      consumed_ = true;
      return Event::Wake;
    }
    return Event::None;
  }
  if (pressed && !consumed_ && nowMs - pressedAtMs_ >= kHoldMs) {
    consumed_ = true;
    standby_ = true;
    return Event::EnterStandby;
  }
  if (!pressed && pressed_) {
    pressed_ = false;
    if (!consumed_) return Event::Home;
  }
  return Event::None;
}

std::uint8_t stationRingLevel(const StationView& v, std::uint32_t nowMs) {
  constexpr std::uint8_t kFull = 255, kGlow = 12, kNoSource = 110;
  if (v.standby) return kGlow;
  if (!v.radioOk) return (nowMs % 250) < 125 ? kFull : 0;
  if (v.pairingSeconds > 0) return (nowMs % 500) < 250 ? kFull : 0;
  bool attention = v.sourceType != SourceType::None && !v.sourceConnected;
  for (const auto& r : v.receivers) {
    attention = attention || r.onBuffer || (!r.online && isValidReceiverId(r.id)) ||
                (r.online && r.batteryPercent <= StationUi::kBatteryWarnPercent);
  }
  if (attention) return (nowMs % 1000) < 500 ? kFull : 0;
  return v.sourceType == SourceType::None ? kNoSource : kFull;
}

}  // namespace tally
