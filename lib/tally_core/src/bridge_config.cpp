#include "bridge_config.h"

#include <cstdlib>
#include <sstream>

namespace tally {
namespace {

bool parseUint(const std::string& s, unsigned long min, unsigned long max, unsigned long& out) {
  if (s.empty() || s.size() > 6) return false;
  for (char c : s) {
    if (c < '0' || c > '9') return false;
  }
  out = std::strtoul(s.c_str(), nullptr, 10);
  return out >= min && out <= max;
}

std::string trim(const std::string& s) {
  const auto b = s.find_first_not_of(" \t\r\n");
  if (b == std::string::npos) return std::string();
  const auto e = s.find_last_not_of(" \t\r\n");
  return s.substr(b, e - b + 1);
}

// Text after the first `n` words.
std::string restAfterWords(const std::string& line, int n) {
  std::size_t pos = 0;
  for (int i = 0; i < n; ++i) {
    pos = line.find_first_not_of(' ', pos);
    if (pos == std::string::npos) return std::string();
    pos = line.find(' ', pos);
    if (pos == std::string::npos) return std::string();
  }
  return trim(line.substr(pos));
}

std::string applyAssign(BridgeConfig& c, const std::string& line,
                        const std::vector<std::string>& w) {
  unsigned long slot = 0;
  if (w.size() < 3 || !parseUint(w[1], 1, kMaxReceivers, slot)) {
    return "usage: assign <slot 1-16> input <n> [me <n>|aux <n>] | scene <name>[|<name>]";
  }
  Assignment& a = c.assignments[slot - 1];
  if (w[2] == "input") {
    unsigned long input = 0;
    if (w.size() < 4 || !parseUint(w[3], 1, 9999, input)) return "input must be 1-9999";
    BusSelector bus;
    if (w.size() >= 6) {
      unsigned long index = 0;
      if (w[4] == "me" && parseUint(w[5], 1, 8, index)) {
        bus = {BusKind::MixEffect, static_cast<std::uint8_t>(index - 1)};
      } else if (w[4] == "aux" && parseUint(w[5], 1, 64, index)) {
        bus = {BusKind::Aux, static_cast<std::uint8_t>(index - 1)};
      } else {
        return "bus must be 'me 1-8' or 'aux 1-64'";
      }
    } else if (w.size() != 4) {
      return "bus must be 'me 1-8' or 'aux 1-64'";
    }
    a = Assignment::forInput(static_cast<std::uint16_t>(input), bus);
    return std::string();
  }
  if (w[2] == "scene") {
    const std::string rest = restAfterWords(line, 3);
    std::vector<std::string> scenes;
    std::stringstream ss(rest);
    std::string scene;
    while (std::getline(ss, scene, '|')) {
      scene = trim(scene);
      if (!scene.empty()) scenes.push_back(scene);
    }
    if (scenes.empty()) return "scene name missing";
    a = Assignment::forScenes(std::move(scenes));
    return std::string();
  }
  return "assign: expected 'input' or 'scene'";
}

}  // namespace

BridgeConfig BridgeConfig::defaults() {
  BridgeConfig c;
  for (std::size_t i = 0; i < kMaxReceivers; ++i) {
    c.assignments[i] = Assignment::forInput(static_cast<std::uint16_t>(i + 1));
  }
  return c;
}

std::string applyConfigLine(BridgeConfig& c, const std::string& rawLine) {
  const std::string line = trim(rawLine);
  if (line.empty() || line[0] == '#') return std::string();
  std::vector<std::string> w;
  {
    std::stringstream ss(line);
    std::string word;
    while (ss >> word) w.push_back(word);
  }
  const std::string& cmd = w[0];

  if (cmd == "source") {
    SourceType type;
    if (w.size() < 2 || !parseSourceType(w[1], type)) return "usage: source <atem|vmix|obs|none> <host> [port]";
    if (type == SourceType::None) {
      c.source = SourceConfig{};
      return std::string();
    }
    if (w.size() < 3 || w.size() > 4) return "usage: source <atem|vmix|obs|none> <host> [port]";
    unsigned long port = 0;
    if (w.size() == 4 && !parseUint(w[3], 1, 65535, port)) return "port must be 1-65535";
    c.source.type = type;
    c.source.host = w[2];
    c.source.port = static_cast<std::uint16_t>(port);
    return std::string();
  }
  if (cmd == "password") {
    c.source.password = restAfterWords(line, 1);
    return std::string();
  }
  if (cmd == "network") {
    unsigned long v = 0;
    if (w.size() != 2 || !parseUint(w[1], 1, 65535, v)) return "network id must be 1-65535";
    c.networkId = static_cast<std::uint16_t>(v);
    return std::string();
  }
  if (cmd == "key") {
    NetworkKey k{};
    if (w.size() != 2 || !keyFromHex(w[1], k) || isZeroKey(k)) return "key must be 32 hex digits, not all zero";
    c.key = k;
    return std::string();
  }
  if (cmd == "name") {
    std::string n = restAfterWords(line, 1);
    if (n.empty()) return "usage: name <text, up to 12 characters>";
    for (char ch : n) {
      if (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) >= 0x7F) {
        return "name: plain letters, digits and spaces only";
      }
    }
    if (n.size() > kStationNameMax) n.resize(kStationNameMax);
    while (!n.empty() && n.back() == ' ') n.pop_back();
    c.name = n;
    return std::string();
  }
  if (cmd == "channel") {
    unsigned long v = 0;
    if (w.size() != 2 || !parseUint(w[1], 1, 13, v)) return "channel must be 1-13";
    c.channel = static_cast<std::uint8_t>(v);
    return std::string();
  }
  if (cmd == "bank") {
    unsigned long v = 0;
    if ((w.size() == 2 || w.size() == 3) && w[1] == "auto") {
      if (w.size() == 3) {
        if (!parseUint(w[2], 1, kMaxBanks, v)) return "usage: bank auto [last bank 1-3]";
        c.autoBank = static_cast<std::uint8_t>(v);
      }
      c.bank = 0;
      return std::string();
    }
    if (w.size() != 2 || !parseUint(w[1], 1, kMaxBanks, v)) return "usage: bank <auto|1-3>";
    c.bank = static_cast<std::uint8_t>(v);
    return std::string();
  }
  if (cmd == "assign") return applyAssign(c, line, w);
  if (cmd == "unassign") {
    unsigned long slot = 0;
    if (w.size() != 2 || !parseUint(w[1], 1, kMaxReceivers, slot)) return "usage: unassign <slot 1-16>";
    c.assignments[slot - 1] = Assignment::none();
    return std::string();
  }
  return "unknown command: " + cmd;
}

int applyConfigText(BridgeConfig& c, const std::string& text) {
  int failed = 0;
  std::stringstream ss(text);
  std::string line;
  while (std::getline(ss, line)) {
    if (!applyConfigLine(c, line).empty()) ++failed;
  }
  return failed;
}

std::string describeAssignment(const Assignment& a) {
  switch (a.kind) {
    case Assignment::Kind::None: return "none";
    case Assignment::Kind::Input: {
      std::string s = "input " + std::to_string(a.input);
      if (a.bus.kind == BusKind::MixEffect) s += " me " + std::to_string(a.bus.index + 1);
      if (a.bus.kind == BusKind::Aux) s += " aux " + std::to_string(a.bus.index + 1);
      return s;
    }
    case Assignment::Kind::ObsScenes: {
      std::string s = "scene ";
      for (std::size_t i = 0; i < a.scenes.size(); ++i) {
        if (i) s += "|";
        s += a.scenes[i];
      }
      return s;
    }
  }
  return "none";
}

std::string serializeConfig(const BridgeConfig& c) {
  std::string out;
  if (c.source.type == SourceType::None) {
    out += "source none\n";
  } else {
    out += "source " + std::string(toString(c.source.type)) + " " + c.source.host;
    if (c.source.port != 0) out += " " + std::to_string(c.source.port);
    out += "\n";
  }
  if (!c.source.password.empty()) out += "password " + c.source.password + "\n";
  out += "network " + std::to_string(c.networkId) + "\n";
  if (!isZeroKey(c.key)) out += "key " + keyToHex(c.key) + "\n";
  out += "name " + c.name + "\n";
  out += "channel " + std::to_string(c.channel) + "\n";
  if (c.bank != 0) {
    out += "bank " + std::to_string(c.bank) + "\n";
  } else if (c.autoBank != 0) {
    out += "bank auto " + std::to_string(c.autoBank) + "\n";
  } else {
    out += "bank auto\n";
  }
  for (std::size_t i = 0; i < kMaxReceivers; ++i) {
    const Assignment& a = c.assignments[i];
    if (a.kind == Assignment::Kind::None) {
      out += "unassign " + std::to_string(i + 1) + "\n";
    } else {
      out += "assign " + std::to_string(i + 1) + " " + describeAssignment(a) + "\n";
    }
  }
  return out;
}

void shiftDefaultAssignments(BridgeConfig& c, std::uint8_t oldBank, std::uint8_t newBank) {
  if (oldBank == newBank || oldBank < 1 || oldBank > kMaxBanks || newBank < 1 || newBank > kMaxBanks) return;
  for (std::size_t i = 0; i < kMaxReceivers; ++i) {
    Assignment& a = c.assignments[i];
    const unsigned slot = static_cast<unsigned>(i + 1);
    if (a.kind == Assignment::Kind::Input && a.bus.kind == BusKind::MainTally &&
        a.input == cameraNumber(oldBank, slot)) {
      a.input = static_cast<std::uint16_t>(cameraNumber(newBank, slot));
    }
  }
}

bool needsNetwork(const BridgeConfig& c) { return isZeroKey(c.key); }

void createNetwork(BridgeConfig& c, std::uint32_t (*random32)(), std::uint8_t channel) {
  std::uint16_t id = 0;
  while (id == kPairingNetwork || id == 0xFFFF) id = static_cast<std::uint16_t>(random32());
  c.networkId = id;
  do {
    for (std::size_t i = 0; i < c.key.size(); i += 4) {
      const std::uint32_t r = random32();
      for (std::size_t b = 0; b < 4; ++b) c.key[i + b] = static_cast<std::uint8_t>(r >> (8 * b));
    }
  } while (isZeroKey(c.key));
  if (channel >= 1 && channel <= 13) c.channel = channel;
}

std::uint8_t pickQuietChannel(const std::uint8_t* channels, const std::int8_t* rssi,
                              std::size_t count) {
  static const std::uint8_t kCandidates[3] = {1, 6, 11};
  long best = -1;
  std::uint8_t bestChannel = 1;
  for (std::uint8_t cand : kCandidates) {
    long load = 0;
    for (std::size_t i = 0; i < count; ++i) {
      const int distance = channels[i] > cand ? channels[i] - cand : cand - channels[i];
      if (distance >= 5) continue;  // 20 MHz channels 5 apart do not overlap
      const long strength = rssi[i] < -95 ? 5 : rssi[i] + 100;  // -100 dBm ~ 0
      load += strength * (5 - distance);
    }
    if (best < 0 || load < best) {
      best = load;
      bestChannel = cand;
    }
  }
  return bestChannel;
}

}  // namespace tally
