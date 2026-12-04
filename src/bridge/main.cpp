// Tally bridge firmware (Olimex ESP32-POE-ISO-EA).
//
// Connects to the configured video source over Ethernet and computes the
// tally of every receiver slot. Section 2 prints changes on the serial
// console; the ESP-NOW transmitter follows in section 3 and the web
// interface in section 4. Configure over the serial console, e.g.:
//
//   source atem 192.168.10.240
//   assign 2 input 5 me 2
//   save
#include <Arduino.h>
#include <ETH.h>

#include <tally_core.h>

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
  printTally();
}

void handleLine(const std::string& line) {
  if (line == "help") {
    Serial.println(
        "commands: show | status | save | reset | source <atem|vmix|obs|none> <host> [port] |\n"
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
    recompute();
    Serial.println("configuration reset to defaults (not connected to any source)");
  } else {
    const std::string error = tally::applyConfigLine(config, line);
    if (!error.empty()) {
      Serial.printf("error: %s\n", error.c_str());
      return;
    }
    if (line.rfind("source", 0) == 0 || line.rfind("password", 0) == 0) {
      source.configure(config.source);
    }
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
  source.begin();
  source.configure(config.source);
  Serial.println("type 'help' for commands");
}

void loop() {
  console.poll();
  if (source.fetch(snapshotVersion, snapshot)) recompute();
  delay(1);
}
