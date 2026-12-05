// Finds the other stations in the network over mDNS and announces this one.
//
// Every station announces the service _tally._tcp (port 80) with TXT entries
//   bank=2 auto=1 ch=6 src=atem host=192.168.10.240 name=Regie
// and looks for the others every kQueryMs in a background task (an mDNS
// query blocks for a few seconds). A station that has not answered for
// kForgetMs is dropped. Grouping by mixer happens in tally::groupPeers().
#pragma once

#include <cstdint>
#include <vector>

#include <tally_core.h>

namespace station_discovery {

constexpr std::uint32_t kQueryMs = 15000;
constexpr std::uint32_t kForgetMs = 60000;

struct Announcement {
  std::uint8_t bank = 1;
  bool bankAuto = true;
  std::uint8_t channel = 1;
  tally::SourceType sourceType = tally::SourceType::None;
  std::string sourceHost;
  std::string name;
};

// Call every loop. Starts mDNS once Ethernet has an address.
void poll(bool hasIp, std::uint16_t networkId);
// Updates the TXT entries when something changed.
void announce(const Announcement& a);
// Stations heard recently (may include this station itself). `version`
// counts updates, so callers can react to new results only.
std::vector<tally::PeerStation> peers(std::uint32_t& version);

}  // namespace station_discovery
