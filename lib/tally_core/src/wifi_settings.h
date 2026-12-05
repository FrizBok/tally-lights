// Wi-Fi mode of a receiver: network, address and the PC hub it reports to.
// Parsed from serial console lines (also sent by the hub's setup page over
// Web Serial), so the rules are unit tested and not buried in the firmware.
//
//   mode espnow|wifi
//   wifi ssid <name, spaces allowed>
//   wifi pass <password, spaces allowed>      (never printed back)
//   wifi ip dhcp | wifi ip <address> <mask> <gateway>
//   wifi power adaptive|full|save
//   hub <address> [port] | hub auto
#pragma once

#include <cstdint>
#include <string>

#include "receiver_controller.h"

namespace tally {

constexpr std::uint16_t kHubPort = 7468;  // UDP, hub and receivers

enum class WifiPower : std::uint8_t {
  Adaptive = 0,  // full radio while Preview/Program or link lost, else modem sleep
  Full = 1,      // never sleep: lowest delay, highest current
  Save = 2,      // always modem sleep: up to one beacon interval (~100 ms) late
};

struct WifiSettings {
  std::string ssid;
  std::string password;
  // 0 = DHCP. Mask and gateway only count with a fixed address.
  std::uint32_t ip = 0;
  std::uint32_t mask = 0;
  std::uint32_t gateway = 0;
  // 0 = not set: the receiver announces itself by broadcast and learns the
  // hub's address from the first signed tally frame.
  std::uint32_t hubIp = 0;
  std::uint16_t hubPort = kHubPort;
  WifiPower power = WifiPower::Adaptive;

  bool configured() const { return !ssid.empty(); }
};

const char* toString(WifiPower p);

struct WifiCommandResult {
  bool recognized = false;  // the line was one of the commands above
  std::string error;        // empty on success
  // The mode changed: the receiver restarts to switch radios.
  bool restartNeeded = false;
  // A network setting changed while in Wi-Fi mode: it takes effect after the
  // next restart ("restart" on the console), so several lines can be sent.
  bool applyOnRestart = false;
};

// Applies one console line. Changes `wifi` or `receiver.link` on success.
WifiCommandResult applyWifiCommand(const std::string& line, WifiSettings& wifi,
                                   ReceiverSettings& receiver);

// Lines for "info"; the password shows as "set" or "not set".
std::string describeWifi(const WifiSettings& wifi, const ReceiverSettings& receiver);

}  // namespace tally
