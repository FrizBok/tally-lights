// Over-the-air protocol between bridge and receivers.
//
// All frames share a 9 byte header and end with a CRC-16/CCITT-FALSE over
// everything before it. Multi-byte fields are little endian. The layout is
// transport independent: ESP-NOW today, a 868 MHz radio later.
//
//   offset size field
//   0      2    magic 'T','L'
//   2      1    protocol version (kProtocolVersion)
//   3      1    frame type (FrameType)
//   4      2    network id (frames from other networks are ignored)
//   6      2    sequence number (wraps)
//   8      1    payload length in bytes
//   9      n    payload
//   9+n    2    crc16
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "tally_types.h"

namespace tally {

constexpr std::uint8_t kMagic0 = 'T';
constexpr std::uint8_t kMagic1 = 'L';
constexpr std::uint8_t kProtocolVersion = 1;
constexpr std::size_t kHeaderSize = 9;
constexpr std::size_t kCrcSize = 2;
// ESP-NOW v1 payload limit; every frame must fit.
constexpr std::size_t kMaxFrameSize = 250;

enum class FrameType : std::uint8_t {
  Tally = 1,     // bridge -> all: tally state of every receiver slot
  Status = 2,    // receiver -> bridge: battery, signal, firmware
  Command = 3,   // bridge -> one receiver: identify, set id, brightness
};

struct FrameHeader {
  FrameType type = FrameType::Tally;
  std::uint16_t networkId = 0;
  std::uint16_t sequence = 0;
};

// --- Tally frame -----------------------------------------------------------

constexpr std::size_t kTallyBytes = (kMaxReceivers * 2 + 7) / 8;  // 10

struct TallyFrame {
  FrameHeader header;
  // Bit 0: source connected. If the bridge lost its video mixer, receivers
  // show a warning instead of trusting stale tally.
  std::uint8_t flags = 0;
  // Index 0 is receiver id 1.
  std::array<TallyState, kMaxReceivers> states{};

  static constexpr std::uint8_t kFlagSourceConnected = 0x01;

  TallyState stateFor(ReceiverId id) const {
    return isValidReceiverId(id) ? states[id - 1] : TallyState::Off;
  }
  void setState(ReceiverId id, TallyState s) {
    if (isValidReceiverId(id)) states[id - 1] = s;
  }
  bool sourceConnected() const { return flags & kFlagSourceConnected; }
};

constexpr std::size_t kTallyPayloadSize = 1 + kTallyBytes;
constexpr std::size_t kTallyFrameSize = kHeaderSize + kTallyPayloadSize + kCrcSize;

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

  static constexpr std::uint8_t kFlagUsbPower = 0x01;
  static constexpr std::uint8_t kFlagCharging = 0x02;
  static constexpr std::uint8_t kFlagLinkLost = 0x04;  // seen recent gap
  // Variant B (USB-C pack + supercap): batteryPercent is the pack estimate,
  // batteryMillivolts the supercap voltage.
  static constexpr std::uint8_t kFlagUsbPack = 0x08;
  static constexpr std::uint8_t kFlagOnBuffer = 0x10;  // pack pulled, on supercap
};

constexpr std::size_t kStatusPayloadSize = 9;
constexpr std::size_t kStatusFrameSize = kHeaderSize + kStatusPayloadSize + kCrcSize;

// --- Command frame ---------------------------------------------------------

enum class CommandType : std::uint8_t {
  Identify = 1,       // arg: seconds to blink
  SetReceiverId = 2,  // arg: new id
  SetBrightness = 3,  // arg: 0..255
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
constexpr std::size_t kCommandFrameSize = kHeaderSize + kCommandPayloadSize + kCrcSize;

// --- Encoding --------------------------------------------------------------

// Each encoder writes into `out` and returns the number of bytes written, or
// 0 if `capacity` is too small.
std::size_t encode(const TallyFrame& f, std::uint8_t* out, std::size_t capacity);
std::size_t encode(const StatusFrame& f, std::uint8_t* out, std::size_t capacity);
std::size_t encode(const CommandFrame& f, std::uint8_t* out, std::size_t capacity);

enum class DecodeResult : std::uint8_t {
  Ok,
  TooShort,
  BadMagic,
  BadVersion,
  BadLength,
  BadCrc,
  WrongType,
  WrongNetwork,
};

const char* toString(DecodeResult r);

// Validates magic, version, length and CRC and returns the header. Does not
// check the network id.
DecodeResult peekHeader(const std::uint8_t* data, std::size_t len, FrameHeader& out);

// Full decoders. `expectedNetwork` must match the frame's network id.
DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    TallyFrame& out);
DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    StatusFrame& out);
DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    CommandFrame& out);

std::uint16_t crc16(const std::uint8_t* data, std::size_t len);

}  // namespace tally
