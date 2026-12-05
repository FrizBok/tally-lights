// Bridge configuration and its text form.
//
// The configuration is stored and edited as plain command lines, one per
// line. The same commands work on the serial console, so the bridge can be
// set up before the web interface exists:
//
//   source atem 192.168.10.240          source type, host, optional port
//   source obs 192.168.10.5 4455
//   password secret words               OBS websocket password (rest of line)
//   network 1                           radio network id (1..65535)
//   key 00112233445566778899aabbccddeeff  station key, 32 hex digits
//   name Regie                          station name shown on receivers (12 chars)
//   channel 6                           radio channel (1..13)
//   bank auto 2                         camera bank: auto (last used 2) or 1..3
//                                       (1 = cameras 1-16, 2 = 17-32, 3 = 33-48)
//   assign 3 input 3                    slot 3 follows input 3, main tally
//   assign 3 input 5 me 2               ... program/preview of M/E 2
//   assign 3 input 5 aux 1              ... program when on Aux 1
//   assign 3 scene Cam 3|Cam 3 close    ... OBS scenes, separated by '|'
//   unassign 3
#pragma once

#include <cstdint>
#include <string>

#include "radio_protocol.h"
#include "sources/source_session.h"
#include "tally_mapping.h"

namespace tally {

struct SourceConfig {
  SourceType type = SourceType::None;
  std::string host;
  std::uint16_t port = 0;  // 0 = protocol default
  std::string password;

  std::uint16_t effectivePort() const { return port != 0 ? port : defaultPort(type); }
};

struct BridgeConfig {
  SourceConfig source;
  // Network id and key are created at the first start (createNetwork()) and
  // handed to receivers when they pair.
  std::uint16_t networkId = 1;
  NetworkKey key{};
  std::string name = "Station";
  std::uint8_t channel = 1;
  // Camera bank of this station: 0 = automatic (next free bank among the
  // stations on the same mixer), 1..kMaxBanks = fixed.
  std::uint8_t bank = 0;
  // With bank auto: the bank last used, kept over a restart (0 = none yet).
  std::uint8_t autoBank = 0;
  AssignmentTable assignments;

  // Slot n follows input n on the main tally.
  static BridgeConfig defaults();
};

// Applies one command line. Returns an empty string on success or an error
// message in English for the console.
std::string applyConfigLine(BridgeConfig& config, const std::string& line);

// Applies many lines (separated by '\n'). Bad lines are skipped; returns the
// number of lines that failed.
int applyConfigText(BridgeConfig& config, const std::string& text);

// Writes the configuration as command lines that applyConfigText() reads
// back into an equal configuration.
std::string serializeConfig(const BridgeConfig& config);

// True while the station has no key yet (fresh or from firmware before 0.8).
bool needsNetwork(const BridgeConfig& config);

// Gives the station its own network: random id (1..65534) and key from
// `random32` (a hardware random source on the ESP32), and the radio channel.
void createNetwork(BridgeConfig& config, std::uint32_t (*random32)(), std::uint8_t channel);

// Of the non-overlapping channels 1, 6 and 11, the one least used by Wi-Fi
// networks nearby. `channels`/`rssi` describe each network found by a scan.
std::uint8_t pickQuietChannel(const std::uint8_t* channels, const std::int8_t* rssi,
                              std::size_t count);

// When the station's bank changes, slots that still follow the default input
// of the old bank (slot n -> input offset+n on the main tally) move to the
// default input of the new bank. Other assignments stay. Banks are 1..kMaxBanks.
void shiftDefaultAssignments(BridgeConfig& config, std::uint8_t oldBank, std::uint8_t newBank);

// One line describing an assignment, e.g. "input 5 me 2".
std::string describeAssignment(const Assignment& a);

}  // namespace tally
