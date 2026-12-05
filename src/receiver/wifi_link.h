// Wi-Fi mode of the receiver: joins a normal access point and exchanges the
// same frames as over ESP-NOW with the PC hub, as UDP datagrams on port 7468.
//
// The hub sends every receiver its tally frames by unicast (a broadcast
// would wait for the next DTIM beacon at the access point). The receiver
// sends its status to the hub; before it knows the hub, and whenever the hub
// has been silent for a while, also as a broadcast, so the hub learns the
// receiver's address. The hub's address is learned from the first signed
// tally frame (see main.cpp), or set with "hub <ip>".
#pragma once

#include <Arduino.h>

#include <tally_core.h>

namespace wifi_link {

struct Datagram {
  std::uint32_t fromIp;  // host order, 0xC0A80A05 = 192.168.10.5
  std::uint16_t fromPort;
  std::uint8_t len;
  std::uint8_t data[tally::kMaxFrameSize];
};

bool begin(const tally::WifiSettings& settings);
// Call every loop: reconnects and reports state changes on the console.
void poll(std::uint32_t nowMs);
bool connected();
std::uint32_t localIp();
std::int8_t rssi();

bool receive(Datagram& out);
bool sendTo(std::uint32_t ip, std::uint16_t port, const std::uint8_t* data, std::size_t len);
bool broadcast(std::uint16_t port, const std::uint8_t* data, std::size_t len);

// Modem sleep between beacons (true) or radio always listening (false).
void setPowerSave(bool on);

// Prints the 2.4 GHz networks in range (console "wifi scan").
void printScan();

tally::MacAddress ownMac();

}  // namespace wifi_link
