// Persists the receiver's number, brightness, network, last channel and
// the Wi-Fi mode settings.
#pragma once

#include <tally_core.h>

namespace receiver_settings {

struct Stored {
  tally::ReceiverSettings settings;
  std::uint8_t channel = 1;
  tally::WifiSettings wifi;  // settings.link == LinkMode::Wifi uses these
};

Stored load();
void save(const Stored& s);

}  // namespace receiver_settings
