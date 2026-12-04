// Blackmagic ATEM switcher protocol (UDP port 9910), the subset needed for
// tally: handshake, acknowledgements, and the commands PrgI, PrvI, AuxS,
// TlIn, TlSr, _pin and InCm. Works the same for ATEM Mini and Constellation.
//
// Packet header (12 bytes, big endian):
//   0-1   flags (upper 5 bits) | length (lower 11 bits)
//   2-3   session id
//   4-5   acknowledged packet id (in ack replies)
//   6-7   retransmit-from id (in retransmit requests)
//   10-11 packet id of this packet (when an ack is requested)
// Payload: commands, each [u16 length][u16 reserved][4 char name][data].
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "source_session.h"

namespace tally {

using Datagram = std::vector<std::uint8_t>;

class AtemSession : public SourceSession {
 public:
  // Highest source id kept in the tally table. Camera inputs are 1..~40;
  // colour bars, media players etc. use ids >= 1000 and are ignored.
  static constexpr std::uint16_t kMaxInputId = 999;
  static constexpr std::uint32_t kHandshakeTimeoutMs = 1000;
  static constexpr std::uint32_t kConnectionTimeoutMs = 5000;

  // Starts a new connection attempt. Returns the hello datagram to send.
  Datagram start(std::uint32_t nowMs);

  // Feeds one received datagram. Datagrams to send back (acks) are appended
  // to `replies`.
  void onDatagram(const std::uint8_t* data, std::size_t len, std::uint32_t nowMs,
                  std::vector<Datagram>& replies);

  // True when the handshake or the connection timed out; call start() again.
  bool needsRestart(std::uint32_t nowMs) const;

  bool established() const { return state_ == State::Established; }
  const std::string& productName() const { return productName_; }
  // Input names by source id ("Camera 1", short names not kept).
  std::string inputName(std::uint16_t id) const;

  // Test hook: number of commands parsed since start().
  std::uint32_t commandCount() const { return commandCount_; }

 private:
  enum class State : std::uint8_t { Closed, SynSent, Established };

  void handleCommands(const std::uint8_t* p, std::size_t len);
  void handleCommand(const char* name, const std::uint8_t* d, std::size_t len);
  Datagram ack(std::uint16_t packetId) const;

  State state_ = State::Closed;
  std::uint16_t sessionId_ = 0;
  std::uint16_t lastReceivedId_ = 0;
  std::uint32_t lastRxMs_ = 0;
  std::uint32_t startedMs_ = 0;
  bool haveTallyBySource_ = false;
  bool initComplete_ = false;
  std::string productName_;
  std::vector<std::pair<std::uint16_t, std::string>> inputNames_;
  std::uint32_t commandCount_ = 0;
};

namespace atem {
// Packet flags (upper 5 bits of byte 0).
constexpr std::uint8_t kAckRequest = 0x01;
constexpr std::uint8_t kNewSessionId = 0x02;
constexpr std::uint8_t kIsRetransmit = 0x04;
constexpr std::uint8_t kRetransmitRequest = 0x08;
constexpr std::uint8_t kAckReply = 0x10;
constexpr std::uint16_t kMaxPacketId = 1u << 15;
constexpr std::size_t kHeaderSize = 12;
}  // namespace atem

}  // namespace tally
