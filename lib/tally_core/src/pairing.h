// Pairing a receiver with a station (bridge), without hardware.
//
// The station opens a pairing window (pair button or menu, 60 s) and
// broadcasts a PairOffer on its own radio channel every 100 ms. A receiver
// whose button is held for 5 s searches all channels for offers, picks the
// strongest station after one full sweep and asks to join with a
// PairRequest. The station answers with a PairAccept; only then does the
// receiver store the network id, key and channel.
//
// PairingWindow is the station side, PairingClient the receiver side.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "radio_protocol.h"
#include "receiver_registry.h"

namespace tally {

// --- Station side ----------------------------------------------------------

struct PairingEvent {
  MacAddress mac{};
  ReceiverId receiverId = kUnassignedReceiver;
  std::uint32_t atMs = 0;
};

class PairingWindow {
 public:
  static constexpr std::uint32_t kOpenMs = 60000;
  static constexpr std::uint32_t kOfferIntervalMs = 100;
  static constexpr std::size_t kMaxEvents = 8;

  void open(std::uint32_t nowMs);
  void close() { open_ = false; }
  bool isOpen(std::uint32_t nowMs) const;
  std::uint32_t remainingMs(std::uint32_t nowMs) const;

  // True when the next PairOffer should go out.
  bool offerDue(std::uint32_t nowMs);
  // Fills the offer for this station.
  PairOfferFrame offer(std::uint16_t networkId, std::uint8_t channel, const NetworkKey& key,
                       const std::string& name);

  // A PairRequest arrived. Returns true (and fills `accept`) if the window is
  // open and the receiver asks for this station's network.
  bool onRequest(const PairRequestFrame& request, std::uint16_t networkId, std::uint32_t nowMs,
                 PairAcceptFrame& accept);

  // Receivers paired in this window, newest last (for the display).
  const std::vector<PairingEvent>& events() const { return events_; }

 private:
  bool open_ = false;
  std::uint32_t openedMs_ = 0;
  std::uint32_t nextOfferMs_ = 0;
  std::uint16_t sequence_ = 0;
  std::vector<PairingEvent> events_;
};

// --- Receiver side ---------------------------------------------------------

class PairingClient {
 public:
  enum class State : std::uint8_t { Idle, Searching, Joining, Paired, Failed };

  static constexpr std::uint8_t kFirstChannel = 1;
  static constexpr std::uint8_t kLastChannel = 13;
  static constexpr std::uint32_t kDwellMs = 250;  // offers come every 100 ms
  static constexpr std::uint32_t kSweepMs = kDwellMs * (kLastChannel - kFirstChannel + 1);
  static constexpr std::uint32_t kTimeoutMs = 60000;
  static constexpr std::uint32_t kRequestIntervalMs = 300;
  static constexpr std::uint32_t kJoinTimeoutMs = 3000;
  static constexpr std::uint32_t kResultShownMs = 4000;  // Paired/Failed, then Idle

  void start(std::uint32_t nowMs);
  void cancel() { state_ = State::Idle; }

  // Call every loop; moves through the states by time.
  void poll(std::uint32_t nowMs);
  State state() const { return state_; }
  bool active() const { return state_ == State::Searching || state_ == State::Joining; }

  // Channel the radio must listen on while active, else 0.
  std::uint8_t channel(std::uint32_t nowMs) const;

  void onOffer(const PairOfferFrame& offer, std::int8_t rssi, std::uint32_t nowMs);
  // Returns true when this accept completes pairing for `ownMac`.
  bool onAccept(const PairAcceptFrame& accept, const MacAddress& ownMac, std::uint32_t nowMs);

  // While joining: writes a PairRequest when one is due, returns its size or 0.
  std::size_t pollRequest(std::uint32_t nowMs, const MacAddress& ownMac, ReceiverId id,
                          std::uint8_t* out, std::size_t capacity);

  // The station chosen (Joining) or joined (Paired).
  const PairOfferFrame& station() const { return chosen_; }
  // Seconds left until the search gives up.
  std::uint32_t secondsLeft(std::uint32_t nowMs) const;

 private:
  State state_ = State::Idle;
  std::uint32_t startMs_ = 0;
  std::uint32_t sweepStartMs_ = 0;
  std::uint32_t joinStartMs_ = 0;
  std::uint32_t nextRequestMs_ = 0;
  std::uint32_t resultMs_ = 0;
  std::uint16_t sequence_ = 0;
  bool haveBest_ = false;
  std::int8_t bestRssi_ = -128;
  PairOfferFrame best_;
  PairOfferFrame chosen_;
};

}  // namespace tally
