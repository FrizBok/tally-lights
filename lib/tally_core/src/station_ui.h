// Operation of the station (bridge) with its colour display, a rotary
// encoder with push button, the pair button and the on/off key. Pure logic: the firmware feeds in the
// input events and a snapshot of the station, draws the Screen it gets back
// and carries out the StationActions.
//
//   Home      live tally of cameras 1..16, source and radio state,
//             one line with the most important warning
//   turn      -> camera list,  click -> menu,  hold the knob 1 s -> back
//   menu "Pairing starten" or BUT1 on the board -> 60 s pairing window,
//             BUT1 again -> stop
//
// Menu: Pairing, Kameras, Quelle, Helligkeit alle, Funkkanal, Bank, Info.
// Camera numbers on screen are global: bank 2 shows slots 1..16 as 17..32.
// "Quelle" picks ATEM/OBS/vMix and the mixer's IP address digit group by
// digit group, so the station can be set up without the web page (only an
// OBS password still needs the web page or the console).
// After kIdleMs without input the display returns to Home.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "indicator.h"
#include "pairing.h"
#include "radio_protocol.h"
#include "receiver_registry.h"
#include "sources/source_session.h"

namespace tally {

constexpr std::size_t kStationGridSlots = 16;  // cameras shown on Home

struct StationReceiver {
  MacAddress mac{};
  ReceiverId id = kUnassignedReceiver;
  bool online = false;
  bool duplicate = false;
  std::uint8_t batteryPercent = 255;  // 255 = unknown
  bool onBuffer = false;              // variant B: AA pack pulled
  std::int8_t rssi = 0;               // weaker of both directions
  std::uint8_t brightness = 0;
};

struct StationView {
  std::string ip;            // or a reason like "kein Kabel"
  std::string sourceName;    // "ATEM", "OBS", "vMix", "keine"
  SourceType sourceType = SourceType::None;
  std::string sourceHost;    // configured mixer address
  bool sourceConnected = false;
  bool radioOk = false;
  std::string stationName;
  std::uint16_t networkId = 0;
  std::uint8_t channel = 1;
  std::string firmware;
  std::uint32_t pairingSeconds = 0;  // > 0 while the window is open
  std::vector<PairingEvent> paired;  // receivers paired in this window
  std::array<TallyState, kStationGridSlots> tally{};
  std::vector<StationReceiver> receivers;
  bool standby = false;  // switched off with the on/off key
  // Camera bank (station_group.h): 1 = cameras 1-16, 2 = 17-32, 3 = 33-48.
  std::uint8_t bank = 1;
  bool bankAuto = true;
  bool bankConflict = false;  // another station on the same mixer uses this bank
  std::uint8_t groupSize = 1; // stations on the same mixer, this one included
};

enum class StationActionType : std::uint8_t {
  StartPairing,
  StopPairing,
  Identify,          // mac
  Unpair,            // mac
  SetBrightnessAll,  // value 0..255
  SetChannel,        // value 1..13
  SetSource,         // source, text = host ("" for none)
  SetBank,           // value 0 = auto, 1..kMaxBanks
};

struct StationAction {
  StationActionType type = StationActionType::StartPairing;
  MacAddress mac{};
  std::uint8_t value = 0;
  SourceType source = SourceType::None;
  std::string text;
};

struct Screen {
  enum class Kind : std::uint8_t { Home, List, Value, Text };
  Kind kind = Kind::Home;
  std::string title;
  std::vector<std::string> lines;  // List: entries, Text: lines
  int selected = -1;               // List: highlighted entry
  std::string value;               // Value: big value in the middle
  std::string hint;                // Value/Text: small line at the bottom
  // Home only: bottom line (warning or name and address).
  std::string footer;
  bool footerAlert = false;
};

class StationUi {
 public:
  static constexpr std::uint32_t kIdleMs = 30000;
  static constexpr std::uint8_t kBatteryWarnPercent = 20;

  void onTurn(int steps, const StationView& view, std::uint32_t nowMs);
  void onClick(const StationView& view, std::uint32_t nowMs);
  void onBack(std::uint32_t nowMs);  // knob held
  void onPairButton(const StationView& view, std::uint32_t nowMs);
  void onHomeKey(std::uint32_t nowMs);  // short press of the on/off key
  // Call every loop: falls back to Home after kIdleMs.
  void poll(const StationView& view, std::uint32_t nowMs);

  Screen screen(const StationView& view, std::uint32_t nowMs) const;

  // Actions to carry out, oldest first; clears the list.
  std::vector<StationAction> takeActions();

  enum class Page : std::uint8_t {
    Home, Menu, Cameras, Camera, ConfirmUnpair, Brightness, Channel, Bank, Info, Pairing,
    SourceType, SourceAddress
  };
  Page page() const { return page_; }

 private:
  void go(Page p, int cursor = 0);
  std::vector<const StationReceiver*> cameraList(const StationView& view) const;
  const StationReceiver* currentCamera(const StationView& view) const;
  int itemCount(const StationView& view) const;
  std::string homeFooter(const StationView& view, bool& alert) const;

  Page page_ = Page::Home;
  int cursor_ = 0;
  MacAddress camera_{};       // Camera / ConfirmUnpair
  int brightnessPercent_ = 40;
  int channel_ = 1;
  int bank_ = 0;  // Bank page: 0 = auto
  SourceType sourceType_ = SourceType::None;
  std::array<int, 4> address_{{192, 168, 10, 240}};
  int octet_ = 0;  // SourceAddress: group being edited
  std::uint32_t lastInputMs_ = 0;
  std::vector<StationAction> actions_;
};

// "192.168.10.240" -> {192,168,10,240}; false if not a dotted IPv4 address.
bool parseIpv4(const std::string& text, std::array<int, 4>& out);
// Source names on the display: ATEM, OBS, vMix, keine.
const char* sourceLabel(SourceType t);

// On/off key with light ring. The station cannot cut its own power (PoE
// keeps it alive), so "off" is a standby: display dark, no tally frames,
// pairing closed, ring dim red. Ethernet, web page and console stay up.
//
//   running:  hold kHoldMs      -> EnterStandby (fires while still held)
//             short press       -> Home (back to the live tally)
//   standby:  press             -> Wake (its release is ignored)
class PowerKey {
 public:
  static constexpr std::uint32_t kHoldMs = 2000;
  enum class Event : std::uint8_t { None, Home, EnterStandby, Wake };

  // pressed: debounced key state.
  Event update(bool pressed, std::uint32_t nowMs);
  bool standby() const { return standby_; }
  void setStandby(bool on) { standby_ = on; }

 private:
  bool standby_ = false;
  bool pressed_ = false;
  bool consumed_ = false;  // this press already did something
  std::uint32_t pressedAtMs_ = 0;
};

// Brightness 0..255 of the single-colour LED ring in the on/off key. The
// colours (red/green/amber) are on the display; the ring only says how the
// station is doing:
//   steady on        running, mixer connected (dimmer without a source)
//   slow blink 1 Hz  needs a look: mixer not connected or a receiver
//                    needs attention (pack pulled, offline, battery low)
//   fast blink 2 Hz  pairing window open
//   flicker 4 Hz     radio failed
//   faint glow       standby
std::uint8_t stationRingLevel(const StationView& view, std::uint32_t nowMs);

// One camera in the list, e.g. "3  PGM  80%  -61"; the number is global
// (bank 2: slot 3 shows as 19).
std::string cameraLine(const StationReceiver& r, TallyState state, std::uint8_t bank = 1);

}  // namespace tally
