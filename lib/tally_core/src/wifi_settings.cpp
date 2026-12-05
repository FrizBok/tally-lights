#include "wifi_settings.h"

#include <cstdio>
#include <sstream>
#include <vector>

#include "station_group.h"

namespace tally {
namespace {

std::vector<std::string> words(const std::string& s) {
  std::istringstream in(s);
  std::vector<std::string> out;
  std::string w;
  while (in >> w) out.push_back(w);
  return out;
}

// Text after the first `n` words, with surrounding blanks removed.
std::string restAfter(const std::string& line, int n) {
  std::size_t pos = 0;
  for (int i = 0; i < n; ++i) {
    pos = line.find_first_not_of(" \t", pos);
    if (pos == std::string::npos) return std::string();
    pos = line.find_first_of(" \t", pos);
    if (pos == std::string::npos) return std::string();
  }
  const std::size_t start = line.find_first_not_of(" \t", pos);
  if (start == std::string::npos) return std::string();
  const std::size_t end = line.find_last_not_of(" \t\r\n");
  return line.substr(start, end - start + 1);
}

bool validMask(std::uint32_t m) {
  // Contiguous ones from the top, not empty.
  return m != 0 && ((~m + 1) & ~m) == 0;
}

}  // namespace

const char* toString(WifiPower p) {
  switch (p) {
    case WifiPower::Full: return "full";
    case WifiPower::Save: return "save";
    default: return "adaptive";
  }
}

WifiCommandResult applyWifiCommand(const std::string& line, WifiSettings& wifi,
                                   ReceiverSettings& receiver) {
  WifiCommandResult r;
  const std::vector<std::string> w = words(line);
  if (w.empty()) return r;

  if (w[0] == "mode") {
    r.recognized = true;
    if (w.size() == 2 && (w[1] == "espnow" || w[1] == "wifi")) {
      const LinkMode mode = w[1] == "wifi" ? LinkMode::Wifi : LinkMode::EspNow;
      if (mode == LinkMode::Wifi && !wifi.configured()) {
        r.error = "set the network first: wifi ssid <name>";
        return r;
      }
      r.restartNeeded = receiver.link != mode;
      receiver.link = mode;
    } else {
      r.error = "mode espnow|wifi";
    }
    return r;
  }

  if (w[0] == "hub") {
    r.recognized = true;
    std::uint32_t ip = 0;
    unsigned port = kHubPort;
    if (w.size() == 2 && w[1] == "auto") {
      wifi.hubIp = 0;
      wifi.hubPort = kHubPort;
    } else if ((w.size() == 2 || w.size() == 3) && parseIp(w[1], ip) && ip != 0 &&
               (w.size() == 2 || (std::sscanf(w[2].c_str(), "%u", &port) == 1 && port >= 1 &&
                                  port <= 65535))) {
      wifi.hubIp = ip;
      wifi.hubPort = static_cast<std::uint16_t>(port);
    } else {
      r.error = "hub <address> [port] | hub auto";
      return r;
    }
    r.applyOnRestart = receiver.link == LinkMode::Wifi;
    return r;
  }

  if (w[0] != "wifi") return r;
  r.recognized = true;
  if (w.size() >= 2 && w[1] == "ssid") {
    const std::string ssid = restAfter(line, 2);
    if (ssid.empty() || ssid.size() > 32) {
      r.error = "wifi ssid <name, 1-32 characters>";
      return r;
    }
    wifi.ssid = ssid;
  } else if (w.size() >= 2 && w[1] == "pass") {
    const std::string pass = restAfter(line, 2);
    // WPA2-Personal: 8-63 characters; "-" clears it for an open network.
    if (pass == "-") {
      wifi.password.clear();
    } else if (pass.size() >= 8 && pass.size() <= 63) {
      wifi.password = pass;
    } else {
      r.error = "wifi pass <8-63 characters> (or - for an open network)";
      return r;
    }
  } else if (w.size() == 3 && w[1] == "ip" && w[2] == "dhcp") {
    wifi.ip = wifi.mask = wifi.gateway = 0;
  } else if (w.size() == 5 && w[1] == "ip") {
    std::uint32_t ip = 0, mask = 0, gw = 0;
    if (!parseIp(w[2], ip) || !parseIp(w[3], mask) || !parseIp(w[4], gw) || ip == 0 ||
        !validMask(mask) || (ip & mask) != (gw & mask)) {
      r.error = "wifi ip <address> <mask> <gateway> (gateway in the same subnet) | wifi ip dhcp";
      return r;
    }
    wifi.ip = ip;
    wifi.mask = mask;
    wifi.gateway = gw;
  } else if (w.size() == 3 && w[1] == "power" &&
             (w[2] == "adaptive" || w[2] == "full" || w[2] == "save")) {
    wifi.power = w[2] == "full" ? WifiPower::Full : w[2] == "save" ? WifiPower::Save : WifiPower::Adaptive;
    return r;  // takes effect at once
  } else {
    r.error =
        "wifi ssid <name> | wifi pass <password> | wifi ip dhcp | wifi ip <address> <mask> <gateway> |\n"
        "  wifi power adaptive|full|save";
    return r;
  }
  r.applyOnRestart = receiver.link == LinkMode::Wifi;
  return r;
}

std::string describeWifi(const WifiSettings& wifi, const ReceiverSettings& receiver) {
  std::string out = std::string("mode ") + (receiver.link == LinkMode::Wifi ? "wifi" : "espnow") + "\n";
  out += "wifi ssid " + (wifi.ssid.empty() ? std::string("(not set)") : "\"" + wifi.ssid + "\"");
  out += ", password " + std::string(wifi.password.empty() ? "not set" : "set") + "\n";
  out += "wifi ip " + (wifi.ip == 0 ? std::string("dhcp")
                                    : ipToString(wifi.ip) + " " + ipToString(wifi.mask) + " " +
                                          ipToString(wifi.gateway)) + "\n";
  out += "hub " + (wifi.hubIp == 0 ? std::string("auto")
                                   : ipToString(wifi.hubIp) + " " + std::to_string(wifi.hubPort)) + "\n";
  out += std::string("wifi power ") + toString(wifi.power) + "\n";
  return out;
}

}  // namespace tally
