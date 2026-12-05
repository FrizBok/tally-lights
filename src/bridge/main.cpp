// Tally bridge firmware (Olimex ESP32-POE-ISO-EA).
//
// Connects to the configured video source over Ethernet, computes the
// tally of every receiver slot and broadcasts it over ESP-NOW. Receivers
// answer with status frames (battery, signal). Configure over the web page
// or the serial console, e.g.:
//
//   source atem 192.168.10.240
//   assign 2 input 5 me 2
//   save
//
// At the first start the station creates its own network (random id and
// key) on the quietest of channels 1/6/11. Receivers join it by pairing:
// pair button, panel menu, web page or console "pair", then hold the
// receiver's button 5 s. Only frames signed with the key count.
//
// Up to 16 cameras per station. More cameras on the same mixer: a second
// (third) station with the same source; the stations find each other over
// mDNS, take banks 1-16 / 17-32 / 33-48 and different radio channels.
#include <Arduino.h>
#include <ETH.h>
#include <WiFi.h>
#include <esp_random.h>

#include <cstdio>
#include <string>
#include <vector>

#include <tally_core.h>

#include "../common/espnow_link.h"
#include "console.h"
#include "settings.h"
#include "source_runner.h"
#include "station_discovery.h"
#include "station_panel.h"
#include "web_ui.h"

namespace {

tally::BridgeConfig config;
SourceRunner source;
tally::SourceSnapshot snapshot;
std::uint32_t snapshotVersion = 0;
tally::TallyFrame frame;
bool frameValid = false;
tally::TxScheduler scheduler;
tally::ReceiverRegistry receivers;
bool radioOk = false;
std::uint16_t commandSequence = 0;
tally::PairingWindow pairing;
// Stations on the same mixer (other than this one) and the bank in use.
std::vector<tally::PeerStation> group;
std::uint8_t activeBank = 1;
bool bankClash = false;
std::uint32_t peersVersion = 0;

void createNetwork();
void updateGroup();

void printTally() {
  Serial.print(frame.sourceConnected() ? "tally:" : "tally: (source disconnected)");
  for (tally::ReceiverId id = 1; id <= tally::kMaxReceivers; ++id) {
    const tally::TallyState s = frame.stateFor(id);
    if (s == tally::TallyState::Off) continue;
    Serial.printf(" %u=%s", id, s == tally::TallyState::Program ? "PGM" : "PVW");
  }
  Serial.println();
}

void recompute() {
  tally::TallyFrame next = frame;
  tally::computeTally(config.assignments, snapshot, next);
  if (!frameValid || next.states != frame.states || next.flags != frame.flags) {
    frame = next;
    frameValid = true;
    scheduler.notifyChanged();
    printTally();
  }
}

void printConfig() {
  Serial.print(tally::serializeConfig(config).c_str());
}

void printStatus() {
  Serial.printf("firmware %u.%u\n", tally::kFirmwareMajor, tally::kFirmwareMinor);
  if (ETH.hasIP()) {
    Serial.printf("ethernet: %s, %s\n", ETH.localIP().toString().c_str(),
                  ETH.fullDuplex() ? "full duplex" : "half duplex");
  } else {
    Serial.println(ETH.linkUp() ? "ethernet: link up, no IP yet" : "ethernet: no link");
  }
  Serial.printf("source: %s\n", source.statusLine().c_str());
  Serial.printf("radio: %s, channel %u, network %u, station \"%s\"\n", radioOk ? "on" : "FAILED",
                config.channel, config.networkId, config.name.c_str());
  Serial.printf("bank %u (cameras %u-%u)%s%s\n", activeBank, tally::cameraNumber(activeBank, 1),
                tally::cameraNumber(activeBank, tally::kMaxReceivers), config.bank == 0 ? ", auto" : "",
                bankClash ? ", SAME BANK AS ANOTHER STATION" : "");
  for (const auto& p : group) {
    Serial.printf("  same mixer: %s \"%s\" bank %u channel %u\n", tally::ipToString(p.ip).c_str(),
                  p.name.c_str(), p.bank, p.channel);
  }
  const std::uint32_t pairLeft = pairing.remainingMs(millis());
  if (station_panel::standby()) Serial.println("standby: no tally frames sent");
  if (pairLeft > 0) Serial.printf("pairing open, %lus left\n", static_cast<unsigned long>(pairLeft / 1000));
  printTally();
}

void printReceivers() {
  const std::uint32_t now = millis();
  if (receivers.all().empty()) {
    Serial.println("no receivers heard yet");
    return;
  }
  Serial.println("slot  mac                battery/pack  signal(rx/tx)  fw    seen");
  for (const auto& r : receivers.all()) {
    const bool duplicate = tally::isValidReceiverId(r.id) && receivers.withId(r.id, now).size() > 1;
    Serial.printf("%-5s %s  %4umV %3u%%%s %4d/%4d dBm  %u.%u  %lus ago%s%s\n",
                  r.id ? std::to_string(r.id).c_str() : "--", tally::macToString(r.mac).c_str(),
                  r.batteryMillivolts, r.batteryPercent == 255 ? 0 : r.batteryPercent,
                  (r.flags & tally::StatusFrame::kFlagUsbPack) ? " PCK"
                  : (r.flags & tally::StatusFrame::kFlagUsbPower) ? " USB" : "    ",
                  r.rssiAtReceiver, r.rssiAtBridge, r.firmwareVersion >> 8,
                  r.firmwareVersion & 0xFF, static_cast<unsigned long>((now - r.lastSeenMs) / 1000),
                  r.online(now) ? "" : " OFFLINE", duplicate ? " DUPLICATE NUMBER" : "");
    if ((r.flags & tally::StatusFrame::kFlagOnBuffer) && r.online(now)) {
      Serial.println("      ^ ON BUFFER: AA pack pulled, swap now");
    }
  }
}

void sendCommand(const tally::PlannedCommand& planned) {
  tally::CommandFrame cmd;
  cmd.header.networkId = config.networkId;
  cmd.header.sequence = ++commandSequence;
  cmd.targetMac = planned.mac;
  cmd.command = planned.type;
  cmd.argument = planned.argument;
  std::uint8_t buf[tally::kMaxFrameSize];
  const std::size_t n = tally::encode(cmd, buf, sizeof buf, config.key);
  // Commands are not acknowledged; send a few times like tally changes.
  for (int i = 0; i < 3; ++i) {
    espnow_link::broadcast(buf, n);
    delay(5);
  }
  // An unpaired receiver no longer reports; drop it from the list now.
  if (planned.type == tally::CommandType::Unpair) receivers.remove(planned.mac);
}

void startPairing() {
  // Pairing from the web page or console wakes a station in standby.
  station_panel::setStandby(false);
  pairing.open(millis());
  Serial.println("pairing open for 60 s: hold the receiver button 5 s");
}

void stopPairing() {
  pairing.close();
  Serial.println("pairing closed");
}

// identify / renumber / brightness / replace (see receiver_commands.h).
// Returns an empty string on success, otherwise the error text.
// `recognized` tells whether the line was a receiver command at all.
std::string runReceiverCommand(const std::string& line, bool& recognized) {
  const tally::CommandPlan plan = tally::planReceiverCommand(line, receivers, millis());
  recognized = plan.recognized;
  if (!plan.recognized) return "unknown command";
  if (!plan.error.empty()) return plan.error;
  for (const auto& c : plan.commands) sendCommand(c);
  return std::string();
}

bool handleReceiverCommand(const std::string& line) {
  if (line == "receivers") {
    printReceivers();
    return true;
  }
  if (line == "pair") {
    startPairing();
    return true;
  }
  if (line == "pair stop") {
    stopPairing();
    return true;
  }
  bool recognized = false;
  const std::string error = runReceiverCommand(line, recognized);
  if (!recognized) return false;
  if (error.empty()) {
    Serial.println("sent");
  } else {
    Serial.printf("error: %s\n", error.c_str());
  }
  return true;
}

// Receiver commands from the web page; never touches the configuration.
std::string webCommand(const std::string& line) {
  if (line == "pair") {
    startPairing();
    return std::string();
  }
  if (line == "pair stop") {
    stopPairing();
    return std::string();
  }
  bool recognized = false;
  return runReceiverCommand(line, recognized);
}

// Applies a configuration line with its side effects (reconnect, radio).
std::string applyLine(const std::string& line) {
  const std::string error = tally::applyConfigLine(config, line);
  if (!error.empty()) return error;
  frame.header.networkId = config.networkId;
  return std::string();
}

// Called after a batch of configuration changes.
void configChanged(const tally::SourceConfig& previousSource, std::uint8_t previousChannel) {
  const tally::SourceConfig& now = config.source;
  if (now.type != previousSource.type || now.host != previousSource.host ||
      now.port != previousSource.port || now.password != previousSource.password) {
    source.configure(now);
  }
  if (config.channel != previousChannel) espnow_link::setChannel(config.channel);
  recompute();
  updateGroup();
}

std::uint32_t ownIp() {
  if (!ETH.hasIP()) return 0;
  const IPAddress a = ETH.localIP();
  return (static_cast<std::uint32_t>(a[0]) << 24) | (static_cast<std::uint32_t>(a[1]) << 16) |
         (static_cast<std::uint32_t>(a[2]) << 8) | a[3];
}

// Bank changed: default assignments follow, receivers get the new offset.
void setActiveBank(std::uint8_t bank) {
  bool save = false;
  if (bank != activeBank) {
    tally::shiftDefaultAssignments(config, activeBank, bank);
    Serial.printf("bank %u -> %u (cameras %u-%u)\n", activeBank, bank, tally::cameraNumber(bank, 1),
                  tally::cameraNumber(bank, tally::kMaxReceivers));
    activeBank = bank;
    frame.bank = bank;
    recompute();
    scheduler.notifyChanged();
    save = true;
  }
  if (config.bank == 0 && config.autoBank != bank) {
    config.autoBank = bank;
    save = true;
  }
  if (save) settings::save(config);
}

// Re-evaluates the group after new mDNS results or a configuration change:
// bank, bank clash, radio channel, and what this station announces.
void updateGroup() {
  std::uint32_t version = 0;
  const std::vector<tally::PeerStation> all = station_discovery::peers(version);
  peersVersion = version;
  group = tally::groupPeers(config.source, ownIp(), all);
  std::uint8_t bank = config.bank;
  if (bank == 0) {
    // Until the first search has finished, keep the bank from last time.
    bank = version == 0 ? (config.autoBank != 0 ? config.autoBank : 1)
                        : tally::chooseBank(0, config.autoBank, ownIp(), group);
  }
  setActiveBank(bank);
  bankClash = tally::bankConflict(activeBank, group);
  const std::uint8_t channel = tally::groupChannel(config.channel, activeBank, ownIp(), group);
  if (channel != config.channel) {
    // Receivers search the new channel by themselves.
    Serial.printf("radio channel %u is used by another station on this mixer, moving to %u\n",
                  config.channel, channel);
    config.channel = channel;
    espnow_link::setChannel(channel);
    settings::save(config);
  }
  station_discovery::Announcement a;
  a.bank = activeBank;
  a.bankAuto = config.bank == 0;
  a.channel = config.channel;
  a.sourceType = config.source.type;
  a.sourceHost = config.source.host;
  a.name = config.name;
  station_discovery::announce(a);
}

std::string ethernetText() {
  if (ETH.hasIP()) return ETH.localIP().toString().c_str();
  return ETH.linkUp() ? "ohne IP" : "kein Kabel";
}

std::string statusJson() {
  tally::BridgeStatus s;
  s.firmware = std::to_string(tally::kFirmwareMajor) + "." + std::to_string(tally::kFirmwareMinor);
  s.ethernet = ethernetText();
  s.sourceStatus = source.statusLine();
  s.sourceConnected = snapshot.connected;
  s.radioOk = radioOk;
  s.uptimeMs = millis();
  s.pairingSeconds = (pairing.remainingMs(s.uptimeMs) + 999) / 1000;
  s.frame = &frame;
  s.receivers = &receivers;
  s.bank = activeBank;
  s.bankConflict = bankClash;
  s.group = &group;
  return tally::statusJson(s, config);
}

std::vector<std::string> applyWebConfig(const std::string& body) {
  // Validate on a copy first so a bad line changes nothing.
  tally::BridgeConfig candidate = config;
  std::vector<std::string> errors;
  std::size_t start = 0;
  while (start <= body.size()) {
    std::size_t end = body.find('\n', start);
    if (end == std::string::npos) end = body.size();
    const std::string line = body.substr(start, end - start);
    const std::string e = tally::applyConfigLine(candidate, line);
    if (!e.empty()) errors.push_back(line + ": " + e);
    start = end + 1;
  }
  if (!errors.empty()) return errors;
  const tally::SourceConfig previousSource = config.source;
  const std::uint8_t previousChannel = config.channel;
  config = candidate;
  frame.header.networkId = config.networkId;
  configChanged(previousSource, previousChannel);
  if (!settings::save(config)) errors.push_back("saving to flash failed");
  return errors;
}

void handleLine(const std::string& line) {
  if (line == "help") {
    Serial.println(
        "commands: show | status | save | reset | receivers | pair | pair stop | standby on|off |\n"
        "  identify <slot|mac> | renumber <slot|mac> <new 0-16> | replace <slot> <mac> |\n"
        "  brightness <slot|mac> <0-255> | unpair <slot|mac> |\n"
        "  source <atem|vmix|obs|none> <host> [port] |\n"
        "  password <text> | name <text> | network <id> | key <32 hex> | channel <1-13> |\n"
        "  bank <auto|1-3> (1 = cameras 1-16, 2 = 17-32, 3 = 33-48) |\n"
        "  assign <slot> input <n> [me <n>|aux <n>] | assign <slot> scene <a>|<b> | unassign <slot>");
  } else if (line == "standby on" || line == "standby off") {
    station_panel::setStandby(line == "standby on");
    Serial.println(station_panel::standby() ? "standby" : "running");
  } else if (line == "show") {
    printConfig();
  } else if (line == "status") {
    printStatus();
  } else if (line == "save") {
    Serial.println(settings::save(config) ? "saved" : "save failed");
  } else if (line == "reset") {
    settings::erase();
    config = tally::BridgeConfig::defaults();
    activeBank = 1;  // defaults are the inputs of bank 1
    frame.bank = 1;
    // A reset station is a new station: receivers must be paired again.
    createNetwork();
    source.configure(config.source);
    espnow_link::setChannel(config.channel);
    frame.header.networkId = config.networkId;
    recompute();
    updateGroup();
    Serial.println("configuration reset to defaults (not connected to any source)");
  } else if (handleReceiverCommand(line)) {
    // handled
  } else {
    const tally::SourceConfig previousSource = config.source;
    const std::uint8_t previousChannel = config.channel;
    const std::string error = applyLine(line);
    if (!error.empty()) {
      Serial.printf("error: %s\n", error.c_str());
      return;
    }
    configChanged(previousSource, previousChannel);
    Serial.println("ok (type 'save' to keep after restart)");
  }
}

Console console(handleLine);

std::uint32_t hardwareRandom() { return esp_random(); }

// First start (or after reset): own network id and key, quietest channel.
void createNetwork() {
  WiFi.mode(WIFI_STA);
  const int found = WiFi.scanNetworks(false, true);
  std::vector<std::uint8_t> channels;
  std::vector<std::int8_t> rssi;
  for (int i = 0; i < found; ++i) {
    channels.push_back(static_cast<std::uint8_t>(WiFi.channel(i)));
    rssi.push_back(static_cast<std::int8_t>(WiFi.RSSI(i)));
  }
  WiFi.scanDelete();
  const std::uint8_t channel = tally::pickQuietChannel(channels.data(), rssi.data(), channels.size());
  tally::createNetwork(config, hardwareRandom, channel);
  Serial.printf("new station network %u on channel %u (%d Wi-Fi networks nearby)\n",
                config.networkId, config.channel, found < 0 ? 0 : found);
  if (!settings::save(config)) Serial.println("ERROR: saving the new network failed");
}

tally::StationView stationView(std::uint32_t now) {
  tally::StationView v;
  v.ip = ethernetText();
  switch (config.source.type) {
    case tally::SourceType::Atem: v.sourceName = "ATEM"; break;
    case tally::SourceType::Obs: v.sourceName = "OBS"; break;
    case tally::SourceType::Vmix: v.sourceName = "vMix"; break;
    default: v.sourceName = "keine"; break;
  }
  v.sourceType = config.source.type;
  v.sourceHost = config.source.host;
  v.sourceConnected = snapshot.connected;
  v.radioOk = radioOk;
  v.stationName = config.name;
  v.networkId = config.networkId;
  v.channel = config.channel;
  v.firmware = std::to_string(tally::kFirmwareMajor) + "." + std::to_string(tally::kFirmwareMinor);
  v.pairingSeconds = (pairing.remainingMs(now) + 999) / 1000;
  v.paired = pairing.events();
  for (std::size_t i = 0; i < tally::kStationGridSlots; ++i) {
    v.tally[i] = frame.stateFor(static_cast<tally::ReceiverId>(i + 1));
  }
  for (const auto& r : receivers.all()) {
    tally::StationReceiver sr;
    sr.mac = r.mac;
    sr.id = r.id;
    sr.online = r.online(now);
    sr.duplicate = tally::isValidReceiverId(r.id) && receivers.withId(r.id, now).size() > 1;
    sr.batteryPercent = r.batteryPercent;
    sr.onBuffer = (r.flags & tally::StatusFrame::kFlagOnBuffer) != 0;
    sr.rssi = r.rssiAtReceiver < r.rssiAtBridge ? r.rssiAtReceiver : r.rssiAtBridge;
    sr.brightness = r.brightness;
    v.receivers.push_back(sr);
  }
  v.standby = station_panel::standby();
  v.bank = activeBank;
  v.bankAuto = config.bank == 0;
  v.bankConflict = bankClash;
  v.groupSize = static_cast<std::uint8_t>(group.size() + 1);
  return v;
}

void runPanelAction(const tally::StationAction& a) {
  switch (a.type) {
    case tally::StationActionType::StartPairing: startPairing(); break;
    case tally::StationActionType::StopPairing: stopPairing(); break;
    case tally::StationActionType::Identify:
      sendCommand({a.mac, tally::CommandType::Identify, 5});
      break;
    case tally::StationActionType::Unpair:
      sendCommand({a.mac, tally::CommandType::Unpair, 0});
      break;
    case tally::StationActionType::SetBrightnessAll:
      for (const auto& r : receivers.all()) {
        if (r.online(millis())) sendCommand({r.mac, tally::CommandType::SetBrightness, a.value});
      }
      break;
    case tally::StationActionType::SetSource: {
      // Same path as the console: "source vmix 192.168.10.5" (default port).
      const std::string line = a.source == tally::SourceType::None
                                   ? std::string("source none")
                                   : std::string("source ") + tally::toString(a.source) + " " + a.text;
      const tally::SourceConfig previousSource = config.source;
      const std::uint8_t previousChannel = config.channel;
      const std::string error = applyLine(line);
      if (!error.empty()) {
        Serial.printf("panel: %s: %s\n", line.c_str(), error.c_str());
        break;
      }
      configChanged(previousSource, previousChannel);
      settings::save(config);
      Serial.printf("panel: %s\n", line.c_str());
      break;
    }
    case tally::StationActionType::SetBank: {
      const std::string line = a.value == 0 ? std::string("bank auto") : "bank " + std::to_string(a.value);
      const tally::SourceConfig previousSource = config.source;
      const std::uint8_t previousChannel = config.channel;
      if (applyLine(line).empty()) {
        configChanged(previousSource, previousChannel);
        settings::save(config);
        Serial.printf("panel: %s\n", line.c_str());
      }
      break;
    }
    case tally::StationActionType::SetChannel: {
      // Receivers find the new channel by themselves within a few seconds.
      const tally::SourceConfig previousSource = config.source;
      const std::uint8_t previousChannel = config.channel;
      config.channel = a.value;
      configChanged(previousSource, previousChannel);
      settings::save(config);
      Serial.printf("radio channel %u\n", config.channel);
      break;
    }
  }
}

void sendPairingFrames(std::uint32_t now) {
  if (!pairing.offerDue(now)) return;
  const tally::PairOfferFrame offer =
      pairing.offer(config.networkId, config.channel, config.key, config.name);
  std::uint8_t buf[tally::kMaxFrameSize];
  const std::size_t n = tally::encode(offer, buf, sizeof buf);
  espnow_link::broadcast(buf, n);
}

void onPairRequest(const RadioPacket& packet, std::uint32_t now) {
  tally::PairRequestFrame request;
  if (tally::decode(packet.data, packet.len, request) != tally::DecodeResult::Ok) return;
  if (request.mac != packet.from) return;  // must ask for itself
  tally::PairAcceptFrame accept;
  if (!pairing.onRequest(request, config.networkId, now, accept)) return;
  std::uint8_t buf[tally::kMaxFrameSize];
  const std::size_t n = tally::encode(accept, buf, sizeof buf);
  espnow_link::broadcast(buf, n);
  Serial.printf("paired %s (number %u)\n", tally::macToString(request.mac).c_str(),
                request.receiverId);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\ntally bridge %u.%u\n", tally::kFirmwareMajor, tally::kFirmwareMinor);

  config = settings::load();
  if (tally::needsNetwork(config)) createNetwork();
  frame.header.networkId = config.networkId;
  // Assignments on flash already belong to this bank.
  activeBank = config.bank != 0 ? config.bank : (config.autoBank != 0 ? config.autoBank : 1);
  frame.bank = activeBank;

  // Pins come from the board definition (LAN8720, clock on GPIO17).
  ETH.begin();
  radioOk = espnow_link::begin(config.channel);
  station_panel::begin();
  if (!radioOk) Serial.println("ERROR: ESP-NOW radio failed to start");
  source.begin();
  source.configure(config.source);
  web_ui::begin({statusJson, [] { return tally::configJson(config); }, applyWebConfig,
                 webCommand});
  updateGroup();
  Serial.println("type 'help' for commands");
}

void loop() {
  console.poll();
  web_ui::poll();
  if (source.fetch(snapshotVersion, snapshot)) recompute();

  const std::uint32_t now = millis();
  station_discovery::poll(ETH.hasIP(), config.networkId);
  static std::uint32_t lastGroupCheck = 0;
  if (now - lastGroupCheck >= 1000) {
    lastGroupCheck = now;
    std::uint32_t version = 0;
    station_discovery::peers(version);
    if (version != peersVersion) updateGroup();
  }
  // Standby (on/off key): receivers lose the signal and show it.
  const bool standby = station_panel::standby();
  if (standby && pairing.isOpen(now)) stopPairing();
  if (scheduler.poll(now) && !standby) {
    ++frame.header.sequence;
    // Receivers from 0.12 echo the stamp: the web page shows the delay.
    frame.hasStamp = true;
    frame.stamp = static_cast<std::uint16_t>(now);
    std::uint8_t buf[tally::kMaxFrameSize];
    const std::size_t n = tally::encode(frame, buf, sizeof buf, config.key);
    espnow_link::broadcast(buf, n);
  }
  sendPairingFrames(now);

  RadioPacket packet;
  while (espnow_link::receive(packet)) {
    tally::FrameHeader header;
    if (tally::peekHeader(packet.data, packet.len, header) != tally::DecodeResult::Ok) continue;
    if (header.networkId == tally::kPairingNetwork) {
      if (header.type == tally::FrameType::PairRequest) onPairRequest(packet, now);
      continue;
    }
    tally::StatusFrame status;
    if (tally::decode(packet.data, packet.len, config.networkId, status, config.key) ==
        tally::DecodeResult::Ok) {
      receivers.onStatus(packet.from, status, packet.rssi, now);
    }
  }

  static std::uint32_t lastPanel = 0;
  if (now - lastPanel >= 20) {
    lastPanel = now;
    for (const auto& action : station_panel::poll(stationView(now), now)) runPanelAction(action);
  }
  static std::uint32_t lastPrune = 0;
  if (now - lastPrune > 60000) {
    lastPrune = now;
    receivers.prune(now);
  }
  delay(1);
}
