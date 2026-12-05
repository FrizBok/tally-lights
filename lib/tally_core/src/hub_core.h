// PC hub: the station's job for receivers in Wi-Fi mode, without I/O.
//
// The hub program (tools/hub) feeds in the mixer snapshot and the UDP
// datagrams that arrive on port 7468, and sends the datagrams this class
// returns. Everything else is the same as on the station: tally mapping,
// banks, frame format, signing, pairing, receiver commands.
//
// Tally frames go to every receiver by unicast (a broadcast would wait at
// the access point for the next DTIM beacon). The hub learns a receiver's
// address from its status frames, which carry the receiver's MAC.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bridge_config.h"
#include "link_timing.h"
#include "pairing.h"
#include "radio_protocol.h"
#include "receiver_commands.h"
#include "receiver_registry.h"

namespace tally {

struct Endpoint {
  std::uint32_t ip = 0;  // host order
  std::uint16_t port = 0;
  bool operator==(const Endpoint& o) const { return ip == o.ip && port == o.port; }
};

struct OutDatagram {
  bool broadcast = false;  // to every receiver in the tally network
  Endpoint to;             // when not broadcast
  std::vector<std::uint8_t> data;
};

class HubCore {
 public:
  // Receivers not heard for this long get no more tally frames.
  static constexpr std::uint32_t kEndpointTimeoutMs = 10000;

  explicit HubCore(const BridgeConfig& config);

  // The configuration changed (network, key, bank, assignments).
  void setConfig(const BridgeConfig& config);
  const BridgeConfig& config() const { return config_; }

  void setSnapshot(const SourceSnapshot& snapshot);
  bool sourceConnected() const { return snapshot_.connected; }
  const TallyFrame& frame() const { return frame_; }

  // A datagram arrived on the hub port.
  void onDatagram(const Endpoint& from, const std::uint8_t* data, std::size_t len,
                  std::uint32_t nowMs, std::vector<OutDatagram>& out);

  // Call often (every few ms): tally frames and pairing offers.
  void poll(std::uint32_t nowMs, std::vector<OutDatagram>& out);

  // Receiver commands as on the station (identify, renumber, brightness,
  // replace, unpair) plus "pair" / "pair stop". Empty string on success.
  // `recognized` is false for lines that are none of these.
  std::string command(const std::string& line, std::uint32_t nowMs, std::vector<OutDatagram>& out,
                      bool& recognized);

  // No tally frames while in standby (receivers show "no signal").
  void setStandby(bool on) { standby_ = on; }
  bool standby() const { return standby_; }

  const ReceiverRegistry& receivers() const { return receivers_; }
  const PairingWindow& pairing() const { return pairing_; }
  // Address of a receiver, false if unknown or silent.
  bool endpointOf(const MacAddress& mac, std::uint32_t nowMs, Endpoint& out) const;
  void prune(std::uint32_t nowMs) { receivers_.prune(nowMs); }

 private:
  struct Known {
    MacAddress mac{};
    Endpoint endpoint;
    std::uint32_t lastMs = 0;
  };

  void recompute();
  void sendCommand(const PlannedCommand& c, std::uint32_t nowMs, std::vector<OutDatagram>& out);
  static OutDatagram datagram(const std::uint8_t* data, std::size_t len, const Endpoint* to);

  BridgeConfig config_;
  SourceSnapshot snapshot_;
  TallyFrame frame_;
  bool frameValid_ = false;
  TxScheduler scheduler_;
  ReceiverRegistry receivers_;
  PairingWindow pairing_;
  std::vector<Known> known_;
  std::uint16_t commandSequence_ = 0;
  bool standby_ = false;
};

}  // namespace tally
