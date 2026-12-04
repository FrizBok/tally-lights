// Tally bridge firmware (Olimex ESP32-POE-ISO-EA).
//
// Connects to the configured video source over Ethernet, computes the
// tally of every receiver slot and broadcasts it over ESP-NOW. Receivers
// answer with status frames (battery, signal). The web interface follows in
// section 4; until then configure over the serial console, e.g.:
//
//   source atem 192.168.10.240
//   assign 2 input 5 me 2
//   save
#include <Arduino.h>
#include <ETH.h>

#include <cstdio>
#include <string>
#include <vector>

#include <tally_core.h>

#include "../common/espnow_link.h"
#include "console.h"
#include "settings.h"
#include "source_runner.h"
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
  Serial.printf("radio: %s, channel %u, network %u\n", radioOk ? "on" : "FAILED", config.channel,
                config.networkId);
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
  const std::size_t n = tally::encode(cmd, buf, sizeof buf);
  // Commands are not acknowledged; send a few times like tally changes.
  for (int i = 0; i < 3; ++i) {
    espnow_link::broadcast(buf, n);
    delay(5);
  }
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
  s.frame = &frame;
  s.receivers = &receivers;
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
        "commands: show | status | save | reset | receivers |\n"
        "  identify <slot|mac> | renumber <slot|mac> <new 0-40> | replace <slot> <mac> |\n"
        "  brightness <slot|mac> <0-255> |\n"
        "  source <atem|vmix|obs|none> <host> [port] |\n"
        "  password <text> | network <id> | channel <1-13> |\n"
        "  assign <slot> input <n> [me <n>|aux <n>] | assign <slot> scene <a>|<b> | unassign <slot>");
  } else if (line == "show") {
    printConfig();
  } else if (line == "status") {
    printStatus();
  } else if (line == "save") {
    Serial.println(settings::save(config) ? "saved" : "save failed");
  } else if (line == "reset") {
    settings::erase();
    config = tally::BridgeConfig::defaults();
    source.configure(config.source);
    espnow_link::setChannel(config.channel);
    frame.header.networkId = config.networkId;
    recompute();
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

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("\ntally bridge %u.%u\n", tally::kFirmwareMajor, tally::kFirmwareMinor);

  config = settings::load();
  frame.header.networkId = config.networkId;

  // Pins come from the board definition (LAN8720, clock on GPIO17).
  ETH.begin();
  radioOk = espnow_link::begin(config.channel);
  if (!radioOk) Serial.println("ERROR: ESP-NOW radio failed to start");
  source.begin();
  source.configure(config.source);
  web_ui::begin({statusJson, [] { return tally::configJson(config); }, applyWebConfig,
                 webCommand});
  Serial.println("type 'help' for commands");
}

void loop() {
  console.poll();
  web_ui::poll();
  if (source.fetch(snapshotVersion, snapshot)) recompute();

  const std::uint32_t now = millis();
  if (scheduler.poll(now)) {
    ++frame.header.sequence;
    std::uint8_t buf[tally::kMaxFrameSize];
    const std::size_t n = tally::encode(frame, buf, sizeof buf);
    espnow_link::broadcast(buf, n);
  }

  RadioPacket packet;
  while (espnow_link::receive(packet)) {
    tally::StatusFrame status;
    if (tally::decode(packet.data, packet.len, config.networkId, status) == tally::DecodeResult::Ok) {
      receivers.onStatus(packet.from, status, packet.rssi, now);
    }
  }
  static std::uint32_t lastPrune = 0;
  if (now - lastPrune > 60000) {
    lastPrune = now;
    receivers.prune(now);
  }
  delay(1);
}
