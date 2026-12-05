#include "station_group.h"

#include <cctype>
#include <cstdio>

namespace tally {

bool parseIp(const std::string& text, std::uint32_t& ip) {
  unsigned a, b, c, d;
  char extra;
  if (std::sscanf(text.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &extra) != 4) return false;
  if (a > 255 || b > 255 || c > 255 || d > 255) return false;
  ip = (a << 24) | (b << 16) | (c << 8) | d;
  return true;
}

std::string ipToString(std::uint32_t ip) {
  char buf[16];
  std::snprintf(buf, sizeof buf, "%u.%u.%u.%u", static_cast<unsigned>(ip >> 24),
                static_cast<unsigned>((ip >> 16) & 0xFF), static_cast<unsigned>((ip >> 8) & 0xFF),
                static_cast<unsigned>(ip & 0xFF));
  return buf;
}

bool sameMixer(const SourceConfig& own, SourceType type, const std::string& host) {
  if (own.type == SourceType::None || own.type != type || own.host.empty()) return false;
  if (own.host.size() != host.size()) return false;
  for (std::size_t i = 0; i < host.size(); ++i) {
    if (std::tolower(static_cast<unsigned char>(own.host[i])) !=
        std::tolower(static_cast<unsigned char>(host[i]))) {
      return false;
    }
  }
  return true;
}

std::vector<PeerStation> groupPeers(const SourceConfig& own, std::uint32_t ownIp,
                                    const std::vector<PeerStation>& peers) {
  std::vector<PeerStation> out;
  for (const PeerStation& p : peers) {
    if (p.ip != ownIp && sameMixer(own, p.sourceType, p.sourceHost)) out.push_back(p);
  }
  return out;
}

std::uint8_t chooseBank(std::uint8_t configured, std::uint8_t current, std::uint32_t ownIp,
                        const std::vector<PeerStation>& group) {
  if (configured >= 1 && configured <= kMaxBanks) return configured;
  bool used[kMaxBanks + 1] = {};
  bool mustYield = current < 1 || current > kMaxBanks;
  for (const PeerStation& p : group) {
    if (p.bank < 1 || p.bank > kMaxBanks) continue;
    used[p.bank] = true;
    if (p.bank == current && (!p.bankAuto || p.ip < ownIp)) mustYield = true;
  }
  if (!mustYield) return current;
  for (std::uint8_t b = 1; b <= kMaxBanks; ++b) {
    if (!used[b]) return b;
  }
  // More stations than banks: keep what we have, bankConflict() reports it.
  return current >= 1 && current <= kMaxBanks ? current : kMaxBanks;
}

bool bankConflict(std::uint8_t bank, const std::vector<PeerStation>& group) {
  for (const PeerStation& p : group) {
    if (p.bank == bank) return true;
  }
  return false;
}

std::uint8_t groupChannel(std::uint8_t current, std::uint8_t bank, std::uint32_t ownIp,
                          const std::vector<PeerStation>& group) {
  bool mustMove = false;
  for (const PeerStation& p : group) {
    if (p.channel != current) continue;
    if (p.bank < bank || (p.bank == bank && p.ip < ownIp)) mustMove = true;
  }
  if (!mustMove) return current;
  static const std::uint8_t kCandidates[3] = {1, 6, 11};
  std::uint8_t best = current;
  int bestUse = -1;
  for (std::uint8_t cand : kCandidates) {
    if (cand == current) continue;
    int use = 0;
    for (const PeerStation& p : group) {
      if (p.channel == cand) ++use;
    }
    if (bestUse < 0 || use < bestUse) {
      bestUse = use;
      best = cand;
    }
  }
  return best;
}

}  // namespace tally
