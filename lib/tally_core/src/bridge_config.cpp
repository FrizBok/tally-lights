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
    return "usage: assign <slot 1-40> input <n> [me <n>|aux <n>] | scene <name>[|<name>]";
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
  if (cmd == "channel") {
    unsigned long v = 0;
    if (w.size() != 2 || !parseUint(w[1], 1, 13, v)) return "channel must be 1-13";
    c.channel = static_cast<std::uint8_t>(v);
    return std::string();
  }
  if (cmd == "assign") return applyAssign(c, line, w);
  if (cmd == "unassign") {
    unsigned long slot = 0;
    if (w.size() != 2 || !parseUint(w[1], 1, kMaxReceivers, slot)) return "usage: unassign <slot 1-40>";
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
  out += "channel " + std::to_string(c.channel) + "\n";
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

}  // namespace tally
