// Persists the receiver's number, brightness, network and last channel.
#pragma once

#include <tally_core.h>

namespace receiver_settings {

struct Stored {
  tally::ReceiverSettings settings;
  std::uint8_t channel = 1;
};

Stored load();
void save(const Stored& s);

}  // namespace receiver_settings
