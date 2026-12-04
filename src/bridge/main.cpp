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

#include <tally_core.h>

#include "../common/espnow_link.h"
#include "console.h"
#include "settings.h"
#include "source_runner.h"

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

std::string macToString(const tally::MacAddress& m) {
  char buf[18];
  std::snprintf(buf, sizeof buf, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4],
                m[5]);
  return buf;
}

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
  Serial.println("slot  mac                battery    signal(rx/tx)  fw    seen");
  for (const auto& r : receivers.all()) {
    const bool duplicate = tally::isValidReceiverId(r.id) && receivers.withId(r.id, now).size() > 1;
    Serial.printf("%-5s %s  %4umV %3u%%%s %4d/%4d dBm  %u.%u  %lus ago%s%s\n",
                  r.id ? std::to_string(r.id).c_str() : "--", macToString(r.mac).c_str(),
                  r.batteryMillivolts, r.batteryPercent == 255 ? 0 : r.batteryPercent,
                  (r.flags & tally::StatusFrame::kFlagUsbPower) ? " USB" : "    ",
                  r.rssiAtReceiver, r.rssiAtBridge, r.firmwareVersion >> 8,
                  r.firmwareVersion & 0xFF, static_cast<unsigned long>((now - r.lastSeenMs) / 1000),
                  r.online(now) ? "" : " OFFLINE", duplicate ? " DUPLICATE NUMBER" : "");
  }
}

// Sends a command to every online receiver that currently uses `slot`.
int sendToSlot(tally::ReceiverId slot, tally::CommandType type, std::uint8_t arg) {
  int sent = 0;
  for (const tally::ReceiverInfo* r : receivers.withId(slot, millis())) {
    tally::CommandFrame cmd;
    cmd.header.networkId = config.networkId;
    cmd.header.sequence = ++commandSequence;
    cmd.targetMac = r->mac;
    cmd.command = type;
    cmd.argument = arg;
    std::uint8_t buf[tally::kMaxFrameSize];
    const std::size_t n = tally::encode(cmd, buf, sizeof buf);
    // Commands are not acknowledged; send a few times like tally changes.
    for (int i = 0; i < 3; ++i) {
      espnow_link::broadcast(buf, n);
      delay(5);
    }
    ++sent;
  }
  return sent;
}

bool handleReceiverCommand(const std::string& line) {
  unsigned slot = 0, value = 0;
  char word[16] = {0};
  const int n = std::sscanf(line.c_str(), "%15s %u %u", word, &slot, &value);
  const std::string cmd = word;
  if (cmd == "receivers") {
    printReceivers();
    return true;
  }
  if (cmd != "identify" && cmd != "renumber" && cmd != "brightness") return false;
  if (n < 2 || !tally::isValidReceiverId(slot)) {
    Serial.println("usage: identify <slot> | renumber <slot> <new 1-40> | brightness <slot> <0-255>");
    return true;
  }
  int sent = 0;
  if (cmd == "identify") {
    sent = sendToSlot(slot, tally::CommandType::Identify, 5);
  } else if (n == 3 && cmd == "renumber" && tally::isValidReceiverId(value)) {
    sent = sendToSlot(slot, tally::CommandType::SetReceiverId, value);
  } else if (n == 3 && cmd == "brightness" && value <= 255) {
    sent = sendToSlot(slot, tally::CommandType::SetBrightness, value);
  } else {
    Serial.println("usage: identify <slot> | renumber <slot> <new 1-40> | brightness <slot> <0-255>");
    return true;
  }
  Serial.printf("sent to %d receiver(s)\n", sent);
  return true;
}

void handleLine(const std::string& line) {
  if (line == "help") {
    Serial.println(
        "commands: show | status | save | reset | receivers | identify <slot> |\n"
        "  renumber <slot> <new> | brightness <slot> <0-255> |\n"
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
    const std::string error = tally::applyConfigLine(config, line);
    if (!error.empty()) {
      Serial.printf("error: %s\n", error.c_str());
      return;
    }
    if (line.rfind("source", 0) == 0 || line.rfind("password", 0) == 0) {
      source.configure(config.source);
    }
    if (line.rfind("channel", 0) == 0) espnow_link::setChannel(config.channel);
    frame.header.networkId = config.networkId;
    recompute();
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
  Serial.println("type 'help' for commands");
}

void loop() {
  console.poll();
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
