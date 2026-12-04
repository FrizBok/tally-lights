// Thin wrapper around ESP-NOW shared by bridge and receiver. Frames are
// always broadcast (the frame carries the network id and, for commands, the
// target address), so no peer list has to be managed. Received frames are
// queued by the Wi-Fi task and read in the main loop.
#pragma once

#include <Arduino.h>

#include <tally_core.h>

struct RadioPacket {
  tally::MacAddress from;
  std::int8_t rssi;
  std::uint8_t len;
  std::uint8_t data[tally::kMaxFrameSize];
};

namespace espnow_link {

// Starts Wi-Fi in station mode without connecting, sets the channel and
// maximum transmit power. `longRange` enables Espressif's LR mode (both
// sides must use it).
bool begin(std::uint8_t channel, bool longRange = false);
bool setChannel(std::uint8_t channel);
bool broadcast(const std::uint8_t* data, std::size_t len);
// Takes the next received packet, false if none is waiting.
bool receive(RadioPacket& out);
tally::MacAddress ownMac();
std::uint32_t droppedPackets();

}  // namespace espnow_link
