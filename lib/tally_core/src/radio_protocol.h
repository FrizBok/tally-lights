// Over-the-air protocol between bridge and receivers.
//
// All frames share a 9 byte header, carry a 4 byte signature made with the
// station key and end with a CRC-16/CCITT-FALSE over everything before it.
// Multi-byte fields are little endian. The layout is transport independent:
// ESP-NOW today, a 868 MHz radio later.
//
//   offset size field
//   0      2    magic 'T','L'
//   2      1    protocol version (kProtocolVersion)
//   3      1    frame type (FrameType)
//   4      2    network id (frames from other networks are ignored)
//   6      2    sequence number (wraps)
//   8      1    payload length in bytes
//   9      n    payload
//   9+n    4    signature: first 4 bytes of HMAC-SHA256(key, bytes 0..9+n-1)
//   13+n   2    crc16
//
// Every station has its own network id and 16 byte key. A receiver learns
// both when it is paired (PairOffer/PairRequest/PairAccept, sent on network 0
// with the all-zero key). Frames with a wrong signature are dropped, so a
// second station nearby can never switch on a tally.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "tally_types.h"

namespace tally {

constexpr std::uint8_t kMagic0 = 'T';
constexpr std::uint8_t kMagic1 = 'L';
constexpr std::uint8_t kProtocolVersion = 3;  // 3: tally frame carries the bank
constexpr std::size_t kHeaderSize = 9;
constexpr std::size_t kTagSize = 4;
constexpr std::size_t kCrcSize = 2;
constexpr std::size_t kTrailerSize = kTagSize + kCrcSize;

using NetworkKey = std::array<std::uint8_t, 16>;
// Pairing frames travel on this network id with the all-zero key.
constexpr std::uint16_t kPairingNetwork = 0;
constexpr NetworkKey kOpenKey{};
// Longest station name in a pair offer.
constexpr std::size_t kStationNameMax = 12;
// ESP-NOW v1 payload limit; every frame must fit.
constexpr std::size_t kMaxFrameSize = 250;

enum class FrameType : std::uint8_t {
  Tally = 1,     // bridge -> all: tally state of every receiver slot
  Status = 2,    // receiver -> bridge: battery, signal, firmware
  Command = 3,   // bridge -> one receiver: identify, set id, brightness
  PairOffer = 4,   // bridge -> all, network 0: "pair with me", while the window is open
  PairRequest = 5, // receiver -> bridge, network 0: "I want to join network n"
  PairAccept = 6,  // bridge -> one receiver, network 0: "joined"
};

struct FrameHeader {
  FrameType type = FrameType::Tally;
  std::uint16_t networkId = 0;
  std::uint16_t sequence = 0;
};

// --- Tally frame -----------------------------------------------------------

constexpr std::size_t kTallyBytes = (kMaxReceivers * 2 + 7) / 8;  // 4

struct TallyFrame {
  FrameHeader header;
  // Bit 0: source connected. If the bridge lost its video mixer, receivers
  // show a warning instead of trusting stale tally.
  std::uint8_t flags = 0;
  // Bank of the station: receivers show cameraNumber(bank, id).
  std::uint8_t bank = 1;
  // Index 0 is receiver id 1.
  std::array<TallyState, kMaxReceivers> states{};
  // Optional (firmware 0.12): low 16 bits of the sender's millisecond clock.
  // The receiver echoes it in its status frame, so the sender can measure
  // how long a tally frame takes to arrive (round trip). Receivers before
  // 0.12 ignore the two extra bytes.
  bool hasStamp = false;
  std::uint16_t stamp = 0;

  static constexpr std::uint8_t kFlagSourceConnected = 0x01;

  TallyState stateFor(ReceiverId id) const {
    return isValidReceiverId(id) ? states[id - 1] : TallyState::Off;
  }
  void setState(ReceiverId id, TallyState s) {
    if (isValidReceiverId(id)) states[id - 1] = s;
  }
  bool sourceConnected() const { return flags & kFlagSourceConnected; }
};

constexpr std::size_t kTallyPayloadSize = 2 + kTallyBytes;
constexpr std::size_t kTallyFrameSize = kHeaderSize + kTallyPayloadSize + kTrailerSize;
constexpr std::size_t kTallyStampSize = 2;

// --- Status frame ----------------------------------------------------------

struct StatusFrame {
  FrameHeader header;
  ReceiverId receiverId = kUnassignedReceiver;
  std::uint16_t batteryMillivolts = 0;
  std::uint8_t batteryPercent = 0;  // 0..100, 255 = unknown
  std::int8_t rssi = 0;             // dBm of last tally frame received
  std::uint8_t flags = 0;
  std::uint16_t firmwareVersion = 0;
  std::uint8_t brightness = 0;      // 0..255 front LED brightness
  // Optional extension (firmware 0.12), sent by every 0.12 receiver:
  // its own MAC (UDP does not tell the hub who sent a frame) and the echo of
  // the last tally stamp with the time it was held before this report.
  bool hasExtension = false;
  std::array<std::uint8_t, 6> mac{};
  bool hasEcho = false;               // false: no stamped frame received yet
  std::uint16_t echoStamp = 0;
  std::uint16_t echoAgeMs = 0;

  static constexpr std::uint8_t kFlagUsbPower = 0x01;
  static constexpr std::uint8_t kFlagCharging = 0x02;
  static constexpr std::uint8_t kFlagLinkLost = 0x04;  // seen recent gap
  // Variant B (USB-C pack + supercap): batteryPercent is the pack estimate,
  // batteryMillivolts the supercap voltage.
  static constexpr std::uint8_t kFlagUsbPack = 0x08;
  static constexpr std::uint8_t kFlagOnBuffer = 0x10;  // pack pulled, on supercap
  static constexpr std::uint8_t kFlagWifi = 0x20;      // connected over Wi-Fi (PC hub)
  static constexpr std::uint8_t kFlagEcho = 0x40;      // echo fields are valid
};

constexpr std::size_t kStatusPayloadSize = 9;
constexpr std::size_t kStatusFrameSize = kHeaderSize + kStatusPayloadSize + kTrailerSize;
constexpr std::size_t kStatusExtensionSize = 10;  // mac 6, echo stamp 2, echo age 2

// --- Command frame ---------------------------------------------------------

enum class CommandType : std::uint8_t {
  Identify = 1,       // arg: seconds to blink
  SetReceiverId = 2,  // arg: new id
  SetBrightness = 3,  // arg: 0..255
  Unpair = 4,         // arg unused: forget network and key
};

struct CommandFrame {
  FrameHeader header;
  // Hardware address of the target so the command reaches exactly one
  // device even before it has an id.
  std::array<std::uint8_t, 6> targetMac{};
  CommandType command = CommandType::Identify;
  std::uint8_t argument = 0;
};

constexpr std::size_t kCommandPayloadSize = 8;
constexpr std::size_t kCommandFrameSize = kHeaderSize + kCommandPayloadSize + kTrailerSize;

// --- Pairing frames ------------------------------------------------------

struct PairOfferFrame {
  FrameHeader header;  // networkId = kPairingNetwork
  std::uint16_t networkId = 0;  // network the receiver joins
  std::uint8_t channel = 1;     // radio channel of that network
  NetworkKey key{};
  char name[kStationNameMax + 1] = {};  // station name, zero terminated
};

constexpr std::size_t kPairOfferPayloadSize = 2 + 1 + 16 + kStationNameMax;
constexpr std::size_t kPairOfferFrameSize = kHeaderSize + kPairOfferPayloadSize + kTrailerSize;

struct PairRequestFrame {
  FrameHeader header;
  std::array<std::uint8_t, 6> mac{};  // requesting receiver
  std::uint16_t networkId = 0;        // network it wants to join
  ReceiverId receiverId = kUnassignedReceiver;
  std::uint16_t firmwareVersion = 0;
};

constexpr std::size_t kPairRequestPayloadSize = 11;
constexpr std::size_t kPairRequestFrameSize =
    kHeaderSize + kPairRequestPayloadSize + kTrailerSize;

struct PairAcceptFrame {
  FrameHeader header;
  std::array<std::uint8_t, 6> targetMac{};
  std::uint16_t networkId = 0;
};

constexpr std::size_t kPairAcceptPayloadSize = 8;
constexpr std::size_t kPairAcceptFrameSize = kHeaderSize + kPairAcceptPayloadSize + kTrailerSize;

// --- Encoding --------------------------------------------------------------

// Each encoder writes into `out` and returns the number of bytes written, or
// 0 if `capacity` is too small. `key` signs the frame; pairing frames always
// use kOpenKey.
std::size_t encode(const TallyFrame& f, std::uint8_t* out, std::size_t capacity,
                   const NetworkKey& key = kOpenKey);
std::size_t encode(const StatusFrame& f, std::uint8_t* out, std::size_t capacity,
                   const NetworkKey& key = kOpenKey);
std::size_t encode(const CommandFrame& f, std::uint8_t* out, std::size_t capacity,
                   const NetworkKey& key = kOpenKey);
std::size_t encode(const PairOfferFrame& f, std::uint8_t* out, std::size_t capacity);
std::size_t encode(const PairRequestFrame& f, std::uint8_t* out, std::size_t capacity);
std::size_t encode(const PairAcceptFrame& f, std::uint8_t* out, std::size_t capacity);

enum class DecodeResult : std::uint8_t {
  Ok,
  TooShort,
  BadMagic,
  BadVersion,
  BadLength,
  BadCrc,
  WrongType,
  WrongNetwork,
  BadSignature,
};

const char* toString(DecodeResult r);

// Validates magic, version, length and CRC and returns the header. Does not
// check the network id or the signature.
DecodeResult peekHeader(const std::uint8_t* data, std::size_t len, FrameHeader& out);

// Full decoders. `expectedNetwork` must match the frame's network id and the
// signature must match `key`.
DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    TallyFrame& out, const NetworkKey& key = kOpenKey);
DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    StatusFrame& out, const NetworkKey& key = kOpenKey);
DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    CommandFrame& out, const NetworkKey& key = kOpenKey);
// Pairing frames: network kPairingNetwork, key kOpenKey.
DecodeResult decode(const std::uint8_t* data, std::size_t len, PairOfferFrame& out);
DecodeResult decode(const std::uint8_t* data, std::size_t len, PairRequestFrame& out);
DecodeResult decode(const std::uint8_t* data, std::size_t len, PairAcceptFrame& out);

// Key as 32 hex digits and back.
std::string keyToHex(const NetworkKey& key);
bool keyFromHex(const std::string& hex, NetworkKey& out);
bool isZeroKey(const NetworkKey& key);

std::uint16_t crc16(const std::uint8_t* data, std::size_t len);

}  // namespace tally
