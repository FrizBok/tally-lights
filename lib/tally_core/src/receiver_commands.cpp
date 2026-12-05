#include "receiver_commands.h"

#include <cctype>
#include <cstdlib>
#include <sstream>

namespace tally {
namespace {

constexpr std::uint8_t kIdentifySeconds = 5;

bool parseNumber(const std::string& text, unsigned max, unsigned& out) {
  if (text.empty() || text.size() > 3) return false;
  for (char c : text) {
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  }
  out = static_cast<unsigned>(std::strtoul(text.c_str(), nullptr, 10));
  return out <= max;
}

int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Resolves "<slot>" (online devices with that number) or "<mac>" (a known device).
std::string resolveTarget(const std::string& text, const ReceiverRegistry& registry,
                          std::uint32_t nowMs, std::vector<MacAddress>& out) {
  MacAddress mac;
  if (parseMac(text, mac)) {
    if (!registry.find(mac)) return "unknown receiver " + text;
    out.push_back(mac);
    return std::string();
  }
  unsigned slot = 0;
  if (!parseNumber(text, kMaxReceivers, slot) || !isValidReceiverId(slot)) {
    return "target must be a number 1-40 or a MAC address";
  }
  for (const ReceiverInfo* r : registry.withId(static_cast<ReceiverId>(slot), nowMs)) {
    out.push_back(r->mac);
  }
  if (out.empty()) return "no online receiver with number " + text;
  return std::string();
}

}  // namespace

bool parseMac(const std::string& text, MacAddress& out) {
  if (text.size() != 17) return false;
  for (std::size_t i = 0; i < 6; ++i) {
    const std::size_t p = i * 3;
    const int hi = hexValue(text[p]);
    const int lo = hexValue(text[p + 1]);
    if (hi < 0 || lo < 0) return false;
    if (i < 5 && text[p + 2] != ':' && text[p + 2] != '-') return false;
    out[i] = static_cast<std::uint8_t>(hi * 16 + lo);
  }
  return true;
}

CommandPlan planReceiverCommand(const std::string& line, const ReceiverRegistry& registry,
                                std::uint32_t nowMs) {
  std::istringstream in(line);
  std::vector<std::string> w;
  for (std::string s; in >> s;) w.push_back(s);
  CommandPlan plan;
  if (w.empty()) return plan;
  const std::string& cmd = w[0];
  if (cmd != "identify" && cmd != "renumber" && cmd != "brightness" && cmd != "replace" &&
      cmd != "unpair") {
    return plan;
  }
  plan.recognized = true;

  if (cmd == "replace") {
    unsigned slot = 0;
    MacAddress mac;
    if (w.size() != 3 || !parseNumber(w[1], kMaxReceivers, slot) || !isValidReceiverId(slot) ||
        !parseMac(w[2], mac)) {
      plan.error = "usage: replace <slot 1-40> <mac>";
      return plan;
    }
    if (!registry.find(mac)) {
      plan.error = "unknown receiver " + w[2];
      return plan;
    }
    for (const ReceiverInfo* r : registry.withId(static_cast<ReceiverId>(slot), nowMs)) {
      if (r->mac != mac) {
        plan.commands.push_back({r->mac, CommandType::SetReceiverId, kUnassignedReceiver});
      }
    }
    plan.commands.push_back({mac, CommandType::SetReceiverId, static_cast<std::uint8_t>(slot)});
    return plan;
  }

  const bool needsValue = cmd != "identify" && cmd != "unpair";
  if (w.size() != (needsValue ? 3u : 2u)) {
    plan.error = cmd == "identify" ? "usage: identify <slot|mac>"
                 : cmd == "unpair" ? "usage: unpair <slot|mac>"
                 : cmd == "renumber" ? "usage: renumber <slot|mac> <new 0-40>"
                                     : "usage: brightness <slot|mac> <0-255>";
    return plan;
  }
  PlannedCommand base;
  if (cmd == "identify") {
    base.type = CommandType::Identify;
    base.argument = kIdentifySeconds;
  } else if (cmd == "unpair") {
    base.type = CommandType::Unpair;
  } else {
    unsigned value = 0;
    const unsigned max = cmd == "renumber" ? kMaxReceivers : 255;
    if (!parseNumber(w[2], max, value)) {
      plan.error = cmd == "renumber" ? "new number must be 0-40" : "brightness must be 0-255";
      return plan;
    }
    base.type = cmd == "renumber" ? CommandType::SetReceiverId : CommandType::SetBrightness;
    base.argument = static_cast<std::uint8_t>(value);
  }
  std::vector<MacAddress> targets;
  plan.error = resolveTarget(w[1], registry, nowMs, targets);
  if (!plan.error.empty()) return plan;
  for (const MacAddress& m : targets) {
    PlannedCommand c = base;
    c.mac = m;
    plan.commands.push_back(c);
  }
  return plan;
}

}  // namespace tally
