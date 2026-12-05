#include "radio_protocol.h"

#include "util/sha256.h"

namespace tally {
namespace {

void put16(std::uint8_t* p, std::uint16_t v) {
  p[0] = static_cast<std::uint8_t>(v & 0xFF);
  p[1] = static_cast<std::uint8_t>(v >> 8);
}

std::uint16_t get16(const std::uint8_t* p) {
  return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

// Writes header, leaves payload to the caller, returns pointer to payload.
std::uint8_t* writeHeader(const FrameHeader& h, FrameType type, std::uint8_t payloadLen,
                          std::uint8_t* out) {
  out[0] = kMagic0;
  out[1] = kMagic1;
  out[2] = kProtocolVersion;
  out[3] = static_cast<std::uint8_t>(type);
  put16(out + 4, h.networkId);
  put16(out + 6, h.sequence);
  out[8] = payloadLen;
  return out + kHeaderSize;
}

void signature(const std::uint8_t* data, std::size_t len, const NetworkKey& key,
               std::uint8_t* out) {
  const Sha256Digest mac = hmacSha256(key.data(), key.size(), data, len);
  for (std::size_t i = 0; i < kTagSize; ++i) out[i] = mac[i];
}

std::size_t finish(std::uint8_t* out, std::size_t payloadLen, const NetworkKey& key) {
  const std::size_t tagPos = kHeaderSize + payloadLen;
  signature(out, tagPos, key, out + tagPos);
  const std::size_t crcPos = tagPos + kTagSize;
  put16(out + crcPos, crc16(out, crcPos));
  return crcPos + kCrcSize;
}

bool signatureOk(const std::uint8_t* data, std::size_t len, const NetworkKey& key) {
  const std::size_t tagPos = len - kTrailerSize;
  std::uint8_t expected[kTagSize];
  signature(data, tagPos, key, expected);
  std::uint8_t diff = 0;
  for (std::size_t i = 0; i < kTagSize; ++i) diff |= expected[i] ^ data[tagPos + i];
  return diff == 0;
}

// Common checks for the typed decoders. On success `payload` points at the
// payload and `payloadLen` holds its length.
DecodeResult open(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                  const NetworkKey& key, FrameType expectedType, std::size_t expectedPayload,
                  FrameHeader& header, const std::uint8_t*& payload,
                  std::size_t* payloadLen = nullptr) {
  DecodeResult r = peekHeader(data, len, header);
  if (r != DecodeResult::Ok) return r;
  if (header.type != expectedType) return DecodeResult::WrongType;
  if (header.networkId != expectedNetwork) return DecodeResult::WrongNetwork;
  // Newer minor revisions may append fields; accept longer payloads.
  if (data[8] < expectedPayload) return DecodeResult::BadLength;
  if (!signatureOk(data, len, key)) return DecodeResult::BadSignature;
  payload = data + kHeaderSize;
  if (payloadLen != nullptr) *payloadLen = data[8];
  return DecodeResult::Ok;
}

}  // namespace

std::uint16_t crc16(const std::uint8_t* data, std::size_t len) {
  // CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF.
  std::uint16_t crc = 0xFFFF;
  for (std::size_t i = 0; i < len; ++i) {
    crc ^= static_cast<std::uint16_t>(data[i]) << 8;
    for (int b = 0; b < 8; ++b) {
      crc = (crc & 0x8000) ? static_cast<std::uint16_t>((crc << 1) ^ 0x1021)
                           : static_cast<std::uint16_t>(crc << 1);
    }
  }
  return crc;
}

std::size_t encode(const TallyFrame& f, std::uint8_t* out, std::size_t capacity,
                   const NetworkKey& key) {
  const std::size_t payload = kTallyPayloadSize + (f.hasStamp ? kTallyStampSize : 0);
  if (capacity < kHeaderSize + payload + kTrailerSize) return 0;
  std::uint8_t* p = writeHeader(f.header, FrameType::Tally, static_cast<std::uint8_t>(payload), out);
  p[0] = f.flags;
  p[1] = f.bank;
  std::uint8_t* bits = p + 2;
  for (std::size_t i = 0; i < kTallyBytes; ++i) bits[i] = 0;
  for (std::size_t i = 0; i < kMaxReceivers; ++i) {
    const std::uint8_t v = static_cast<std::uint8_t>(f.states[i]) & 0x03;
    bits[i / 4] |= static_cast<std::uint8_t>(v << ((i % 4) * 2));
  }
  if (f.hasStamp) put16(p + kTallyPayloadSize, f.stamp);
  return finish(out, payload, key);
}

std::size_t encode(const StatusFrame& f, std::uint8_t* out, std::size_t capacity,
                   const NetworkKey& key) {
  const std::size_t payload = kStatusPayloadSize + (f.hasExtension ? kStatusExtensionSize : 0);
  if (capacity < kHeaderSize + payload + kTrailerSize) return 0;
  std::uint8_t* p = writeHeader(f.header, FrameType::Status, static_cast<std::uint8_t>(payload), out);
  p[0] = f.receiverId;
  put16(p + 1, f.batteryMillivolts);
  p[3] = f.batteryPercent;
  p[4] = static_cast<std::uint8_t>(f.rssi);
  p[5] = static_cast<std::uint8_t>(
      f.hasExtension && f.hasEcho ? f.flags | StatusFrame::kFlagEcho
                                  : f.flags & ~StatusFrame::kFlagEcho);
  put16(p + 6, f.firmwareVersion);
  p[8] = f.brightness;
  if (f.hasExtension) {
    std::uint8_t* x = p + kStatusPayloadSize;
    for (std::size_t i = 0; i < 6; ++i) x[i] = f.mac[i];
    put16(x + 6, f.hasEcho ? f.echoStamp : 0);
    put16(x + 8, f.hasEcho ? f.echoAgeMs : 0);
  }
  return finish(out, payload, key);
}

std::size_t encode(const CommandFrame& f, std::uint8_t* out, std::size_t capacity,
                   const NetworkKey& key) {
  if (capacity < kCommandFrameSize) return 0;
  std::uint8_t* p = writeHeader(f.header, FrameType::Command, kCommandPayloadSize, out);
  for (std::size_t i = 0; i < 6; ++i) p[i] = f.targetMac[i];
  p[6] = static_cast<std::uint8_t>(f.command);
  p[7] = f.argument;
  return finish(out, kCommandPayloadSize, key);
}

DecodeResult peekHeader(const std::uint8_t* data, std::size_t len, FrameHeader& out) {
  if (data == nullptr || len < kHeaderSize + kTrailerSize) return DecodeResult::TooShort;
  if (data[0] != kMagic0 || data[1] != kMagic1) return DecodeResult::BadMagic;
  if (data[2] != kProtocolVersion) return DecodeResult::BadVersion;
  const std::size_t payloadLen = data[8];
  if (kHeaderSize + payloadLen + kTrailerSize != len) return DecodeResult::BadLength;
  const std::size_t crcPos = kHeaderSize + payloadLen + kTagSize;
  if (crc16(data, crcPos) != get16(data + crcPos)) return DecodeResult::BadCrc;
  out.type = static_cast<FrameType>(data[3]);
  out.networkId = get16(data + 4);
  out.sequence = get16(data + 6);
  return DecodeResult::Ok;
}

DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    TallyFrame& out, const NetworkKey& key) {
  const std::uint8_t* p = nullptr;
  FrameHeader h;
  std::size_t payloadLen = 0;
  DecodeResult r = open(data, len, expectedNetwork, key, FrameType::Tally, kTallyPayloadSize, h,
                        p, &payloadLen);
  if (r != DecodeResult::Ok) return r;
  out.header = h;
  out.flags = p[0];
  out.bank = p[1] >= 1 && p[1] <= kMaxBanks ? p[1] : 1;
  const std::uint8_t* bits = p + 2;
  for (std::size_t i = 0; i < kMaxReceivers; ++i) {
    std::uint8_t v = (bits[i / 4] >> ((i % 4) * 2)) & 0x03;
    // Reserved value 3 is treated as off: never show a state we don't know.
    out.states[i] = v <= 2 ? static_cast<TallyState>(v) : TallyState::Off;
  }
  out.hasStamp = payloadLen >= kTallyPayloadSize + kTallyStampSize;
  out.stamp = out.hasStamp ? get16(p + kTallyPayloadSize) : 0;
  return DecodeResult::Ok;
}

DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    StatusFrame& out, const NetworkKey& key) {
  const std::uint8_t* p = nullptr;
  FrameHeader h;
  std::size_t payloadLen = 0;
  DecodeResult r = open(data, len, expectedNetwork, key, FrameType::Status, kStatusPayloadSize, h,
                        p, &payloadLen);
  if (r != DecodeResult::Ok) return r;
  out.header = h;
  out.receiverId = p[0];
  out.batteryMillivolts = get16(p + 1);
  out.batteryPercent = p[3];
  out.rssi = static_cast<std::int8_t>(p[4]);
  out.flags = p[5];
  out.firmwareVersion = get16(p + 6);
  out.brightness = p[8];
  out.hasExtension = payloadLen >= kStatusPayloadSize + kStatusExtensionSize;
  out.hasEcho = false;
  if (out.hasExtension) {
    const std::uint8_t* x = p + kStatusPayloadSize;
    for (std::size_t i = 0; i < 6; ++i) out.mac[i] = x[i];
    out.hasEcho = (out.flags & StatusFrame::kFlagEcho) != 0;
    out.echoStamp = get16(x + 6);
    out.echoAgeMs = get16(x + 8);
  }
  return DecodeResult::Ok;
}

DecodeResult decode(const std::uint8_t* data, std::size_t len, std::uint16_t expectedNetwork,
                    CommandFrame& out, const NetworkKey& key) {
  const std::uint8_t* p = nullptr;
  FrameHeader h;
  DecodeResult r =
      open(data, len, expectedNetwork, key, FrameType::Command, kCommandPayloadSize, h, p);
  if (r != DecodeResult::Ok) return r;
  out.header = h;
  for (std::size_t i = 0; i < 6; ++i) out.targetMac[i] = p[i];
  out.command = static_cast<CommandType>(p[6]);
  out.argument = p[7];
  return DecodeResult::Ok;
}

std::size_t encode(const PairOfferFrame& f, std::uint8_t* out, std::size_t capacity) {
  if (capacity < kPairOfferFrameSize) return 0;
  FrameHeader h = f.header;
  h.networkId = kPairingNetwork;
  std::uint8_t* p = writeHeader(h, FrameType::PairOffer, kPairOfferPayloadSize, out);
  put16(p, f.networkId);
  p[2] = f.channel;
  for (std::size_t i = 0; i < f.key.size(); ++i) p[3 + i] = f.key[i];
  std::uint8_t* name = p + 3 + f.key.size();
  bool ended = false;
  for (std::size_t i = 0; i < kStationNameMax; ++i) {
    if (f.name[i] == '\0') ended = true;
    name[i] = ended ? 0 : static_cast<std::uint8_t>(f.name[i]);
  }
  return finish(out, kPairOfferPayloadSize, kOpenKey);
}

std::size_t encode(const PairRequestFrame& f, std::uint8_t* out, std::size_t capacity) {
  if (capacity < kPairRequestFrameSize) return 0;
  FrameHeader h = f.header;
  h.networkId = kPairingNetwork;
  std::uint8_t* p = writeHeader(h, FrameType::PairRequest, kPairRequestPayloadSize, out);
  for (std::size_t i = 0; i < 6; ++i) p[i] = f.mac[i];
  put16(p + 6, f.networkId);
  p[8] = f.receiverId;
  put16(p + 9, f.firmwareVersion);
  return finish(out, kPairRequestPayloadSize, kOpenKey);
}

std::size_t encode(const PairAcceptFrame& f, std::uint8_t* out, std::size_t capacity) {
  if (capacity < kPairAcceptFrameSize) return 0;
  FrameHeader h = f.header;
  h.networkId = kPairingNetwork;
  std::uint8_t* p = writeHeader(h, FrameType::PairAccept, kPairAcceptPayloadSize, out);
  for (std::size_t i = 0; i < 6; ++i) p[i] = f.targetMac[i];
  put16(p + 6, f.networkId);
  return finish(out, kPairAcceptPayloadSize, kOpenKey);
}

DecodeResult decode(const std::uint8_t* data, std::size_t len, PairOfferFrame& out) {
  const std::uint8_t* p = nullptr;
  FrameHeader h;
  DecodeResult r = open(data, len, kPairingNetwork, kOpenKey, FrameType::PairOffer,
                        kPairOfferPayloadSize, h, p);
  if (r != DecodeResult::Ok) return r;
  out.header = h;
  out.networkId = get16(p);
  out.channel = p[2];
  for (std::size_t i = 0; i < out.key.size(); ++i) out.key[i] = p[3 + i];
  const std::uint8_t* name = p + 3 + out.key.size();
  for (std::size_t i = 0; i < kStationNameMax; ++i) {
    // Printable ASCII only; the name goes straight to a display.
    const std::uint8_t c = name[i];
    out.name[i] = (c >= 0x20 && c < 0x7F) ? static_cast<char>(c) : '\0';
    if (c == 0) break;
  }
  out.name[kStationNameMax] = '\0';
  return DecodeResult::Ok;
}

DecodeResult decode(const std::uint8_t* data, std::size_t len, PairRequestFrame& out) {
  const std::uint8_t* p = nullptr;
  FrameHeader h;
  DecodeResult r = open(data, len, kPairingNetwork, kOpenKey, FrameType::PairRequest,
                        kPairRequestPayloadSize, h, p);
  if (r != DecodeResult::Ok) return r;
  out.header = h;
  for (std::size_t i = 0; i < 6; ++i) out.mac[i] = p[i];
  out.networkId = get16(p + 6);
  out.receiverId = p[8];
  out.firmwareVersion = get16(p + 9);
  return DecodeResult::Ok;
}

DecodeResult decode(const std::uint8_t* data, std::size_t len, PairAcceptFrame& out) {
  const std::uint8_t* p = nullptr;
  FrameHeader h;
  DecodeResult r = open(data, len, kPairingNetwork, kOpenKey, FrameType::PairAccept,
                        kPairAcceptPayloadSize, h, p);
  if (r != DecodeResult::Ok) return r;
  out.header = h;
  for (std::size_t i = 0; i < 6; ++i) out.targetMac[i] = p[i];
  out.networkId = get16(p + 6);
  return DecodeResult::Ok;
}

std::string keyToHex(const NetworkKey& key) {
  static const char* kDigits = "0123456789abcdef";
  std::string s;
  for (std::uint8_t b : key) {
    s += kDigits[b >> 4];
    s += kDigits[b & 0x0F];
  }
  return s;
}

bool keyFromHex(const std::string& hex, NetworkKey& out) {
  if (hex.size() != out.size() * 2) return false;
  auto nibble = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  NetworkKey k{};
  for (std::size_t i = 0; i < k.size(); ++i) {
    const int hi = nibble(hex[i * 2]), lo = nibble(hex[i * 2 + 1]);
    if (hi < 0 || lo < 0) return false;
    k[i] = static_cast<std::uint8_t>(hi << 4 | lo);
  }
  out = k;
  return true;
}

bool isZeroKey(const NetworkKey& key) {
  for (std::uint8_t b : key) {
    if (b != 0) return false;
  }
  return true;
}

const char* toString(DecodeResult r) {
  switch (r) {
    case DecodeResult::Ok: return "ok";
    case DecodeResult::TooShort: return "too short";
    case DecodeResult::BadMagic: return "bad magic";
    case DecodeResult::BadVersion: return "bad version";
    case DecodeResult::BadLength: return "bad length";
    case DecodeResult::BadCrc: return "bad crc";
    case DecodeResult::WrongType: return "wrong type";
    case DecodeResult::WrongNetwork: return "wrong network";
    case DecodeResult::BadSignature: return "bad signature";
  }
  return "?";
}

}  // namespace tally
