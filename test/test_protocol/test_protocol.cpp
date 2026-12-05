#include <unity.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "radio_protocol.h"
#include "util/sha256.h"

using namespace tally;

void setUp() {}
void tearDown() {}

// Recomputes signature and CRC after a test changed the payload.
static void resign(std::uint8_t* buf, std::size_t n, const NetworkKey& key) {
  const std::size_t tagPos = n - kTrailerSize;
  const Sha256Digest mac = hmacSha256(key.data(), key.size(), buf, tagPos);
  for (std::size_t i = 0; i < kTagSize; ++i) buf[tagPos + i] = mac[i];
  const std::uint16_t crc = crc16(buf, n - 2);
  buf[n - 2] = crc & 0xFF;
  buf[n - 1] = crc >> 8;
}

static const NetworkKey kKey = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

static void test_crc16_known_vector() {
  const char* s = "123456789";
  TEST_ASSERT_EQUAL_HEX16(0x29B1, crc16(reinterpret_cast<const std::uint8_t*>(s), 9));
}

static void test_tally_frame_size_fits_espnow() {
  TEST_ASSERT_EQUAL(21, kTallyFrameSize);  // 9 header + 6 payload + 4 signature + 2 crc
  TEST_ASSERT_TRUE(kTallyFrameSize <= kMaxFrameSize);
  TEST_ASSERT_TRUE(kStatusFrameSize <= kMaxFrameSize);
  TEST_ASSERT_TRUE(kCommandFrameSize <= kMaxFrameSize);
  TEST_ASSERT_TRUE(kPairOfferFrameSize <= kMaxFrameSize);
}

static void test_tally_roundtrip_all_slots() {
  TallyFrame f;
  f.header.networkId = 0xBEEF;
  f.header.sequence = 0x1234;
  f.flags = TallyFrame::kFlagSourceConnected;
  for (std::size_t i = 0; i < kMaxReceivers; ++i) f.states[i] = static_cast<TallyState>(i % 3);

  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(f, buf, sizeof buf);
  TEST_ASSERT_EQUAL(kTallyFrameSize, n);

  TallyFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 0xBEEF, d));
  TEST_ASSERT_EQUAL_HEX16(0x1234, d.header.sequence);
  TEST_ASSERT_TRUE(d.sourceConnected());
  for (std::size_t i = 0; i < kMaxReceivers; ++i) {
    TEST_ASSERT_EQUAL(static_cast<int>(f.states[i]), static_cast<int>(d.states[i]));
  }
}

static void test_tally_wire_layout() {
  // Pin the byte layout so firmware versions stay compatible.
  TallyFrame f;
  f.header.networkId = 0x0102;
  f.header.sequence = 0x0304;
  f.setState(1, TallyState::Program);   // bits 0-1 of byte 0 -> 0b10
  f.setState(2, TallyState::Preview);   // bits 2-3 of byte 0 -> 0b01
  f.setState(16, TallyState::Program);  // bits 6-7 of byte 3 -> 0b10
  f.bank = 2;
  std::uint8_t buf[kMaxFrameSize];
  encode(f, buf, sizeof buf);
  const std::uint8_t expectedHeader[] = {'T', 'L', 3, 1, 0x02, 0x01, 0x04, 0x03, 6};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expectedHeader, buf, sizeof expectedHeader);
  TEST_ASSERT_EQUAL_HEX8(0x00, buf[9]);   // flags
  TEST_ASSERT_EQUAL_HEX8(0x02, buf[10]);  // bank
  TEST_ASSERT_EQUAL_HEX8(0x06, buf[11]);
  TEST_ASSERT_EQUAL_HEX8(0x80, buf[14]);
  TallyFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, kTallyFrameSize, 0x0102, d));
  TEST_ASSERT_EQUAL(2, d.bank);
  TEST_ASSERT_EQUAL(19u, cameraNumber(d.bank, 3));
  TEST_ASSERT_EQUAL(3u, cameraNumber(1, 3));
}

static void test_state_for_out_of_range_is_off() {
  TallyFrame f;
  f.states.fill(TallyState::Program);
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Off), static_cast<int>(f.stateFor(0)));
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Off), static_cast<int>(f.stateFor(17)));
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Program), static_cast<int>(f.stateFor(16)));
}

static void test_decode_rejects_corruption() {
  TallyFrame f;
  f.header.networkId = 7;
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(f, buf, sizeof buf);
  TallyFrame d;

  TEST_ASSERT_EQUAL(DecodeResult::WrongNetwork, decode(buf, n, 8, d));
  TEST_ASSERT_EQUAL(DecodeResult::TooShort, decode(buf, 5, 7, d));
  TEST_ASSERT_EQUAL(DecodeResult::BadLength, decode(buf, n - 1, 7, d));

  // Flip every single bit of the frame: each must be rejected.
  for (std::size_t byte = 0; byte < n; ++byte) {
    for (int bit = 0; bit < 8; ++bit) {
      std::uint8_t copy[kMaxFrameSize];
      std::memcpy(copy, buf, n);
      copy[byte] ^= static_cast<std::uint8_t>(1u << bit);
      TEST_ASSERT_NOT_EQUAL(DecodeResult::Ok, decode(copy, n, 7, d));
    }
  }
}

static void test_reserved_state_value_decodes_as_off() {
  TallyFrame f;
  f.header.networkId = 1;
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(f, buf, sizeof buf);
  buf[10] = 0x03;  // slot 1 = reserved value 3
  resign(buf, n, kOpenKey);
  TallyFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 1, d));
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Off), static_cast<int>(d.stateFor(1)));
}

static void test_decode_wrong_type() {
  StatusFrame s;
  s.header.networkId = 1;
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(s, buf, sizeof buf);
  TallyFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::WrongType, decode(buf, n, 1, d));
}

static void test_status_roundtrip() {
  StatusFrame s;
  s.header.networkId = 42;
  s.header.sequence = 65535;
  s.receiverId = 17;
  s.batteryMillivolts = 3912;
  s.batteryPercent = 76;
  s.rssi = -71;
  s.flags = StatusFrame::kFlagUsbPower | StatusFrame::kFlagCharging;
  s.firmwareVersion = 0x0102;
  s.brightness = 128;
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(s, buf, sizeof buf);
  TEST_ASSERT_EQUAL(kStatusFrameSize, n);
  StatusFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 42, d));
  TEST_ASSERT_EQUAL(17, d.receiverId);
  TEST_ASSERT_EQUAL(3912, d.batteryMillivolts);
  TEST_ASSERT_EQUAL(76, d.batteryPercent);
  TEST_ASSERT_EQUAL(-71, d.rssi);
  TEST_ASSERT_EQUAL(s.flags, d.flags);
  TEST_ASSERT_EQUAL_HEX16(0x0102, d.firmwareVersion);
  TEST_ASSERT_EQUAL(128, d.brightness);
}

static void test_command_roundtrip() {
  CommandFrame c;
  c.header.networkId = 3;
  c.targetMac = {0x24, 0x6F, 0x28, 0xAA, 0xBB, 0xCC};
  c.command = CommandType::SetReceiverId;
  c.argument = 12;
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(c, buf, sizeof buf);
  TEST_ASSERT_EQUAL(kCommandFrameSize, n);
  CommandFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 3, d));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(c.targetMac.data(), d.targetMac.data(), 6);
  TEST_ASSERT_EQUAL(static_cast<int>(CommandType::SetReceiverId), static_cast<int>(d.command));
  TEST_ASSERT_EQUAL(12, d.argument);
}

static void test_encode_rejects_small_buffer() {
  TallyFrame f;
  std::uint8_t buf[kTallyFrameSize - 1];
  TEST_ASSERT_EQUAL(0, encode(f, buf, sizeof buf));
}

static void test_hmac_sha256_rfc4231_case2() {
  const std::string key = "Jefe";
  const std::string data = "what do ya want for nothing?";
  const Sha256Digest d =
      hmacSha256(reinterpret_cast<const std::uint8_t*>(key.data()), key.size(),
                 reinterpret_cast<const std::uint8_t*>(data.data()), data.size());
  const std::uint8_t expected[] = {0x5b, 0xdc, 0xc1, 0x46, 0xbf, 0x60, 0x75, 0x4e,
                                   0x6a, 0x04, 0x24, 0x26, 0x08, 0x95, 0x75, 0xc7,
                                   0x5a, 0x00, 0x3f, 0x08, 0x9d, 0x27, 0x39, 0x83,
                                   0x9d, 0xec, 0x58, 0xb9, 0x64, 0xec, 0x38, 0x43};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, d.data(), 32);
}

static void test_signature_needs_the_right_key() {
  TallyFrame f;
  f.header.networkId = 7;
  f.setState(2, TallyState::Program);
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(f, buf, sizeof buf, kKey);
  TallyFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 7, d, kKey));
  TEST_ASSERT_EQUAL(DecodeResult::BadSignature, decode(buf, n, 7, d));  // open key
  NetworkKey other = kKey;
  other[15] ^= 1;
  TEST_ASSERT_EQUAL(DecodeResult::BadSignature, decode(buf, n, 7, d, other));

  // A station with the same network id but another key: valid CRC, still dropped.
  const std::size_t m = encode(f, buf, sizeof buf, other);
  TEST_ASSERT_EQUAL(DecodeResult::BadSignature, decode(buf, m, 7, d, kKey));
}

static void test_pair_offer_roundtrip() {
  PairOfferFrame o;
  o.header.networkId = 555;  // ignored: pairing frames always use network 0
  o.networkId = 0xA1B2;
  o.channel = 11;
  o.key = kKey;
  std::snprintf(o.name, sizeof o.name, "%s", "Regie links");
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(o, buf, sizeof buf);
  TEST_ASSERT_EQUAL(kPairOfferFrameSize, n);
  FrameHeader h;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, peekHeader(buf, n, h));
  TEST_ASSERT_EQUAL(kPairingNetwork, h.networkId);
  PairOfferFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, d));
  TEST_ASSERT_EQUAL_HEX16(0xA1B2, d.networkId);
  TEST_ASSERT_EQUAL(11, d.channel);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(kKey.data(), d.key.data(), 16);
  TEST_ASSERT_EQUAL_STRING("Regie links", d.name);
}

static void test_pair_offer_name_is_sanitized() {
  PairOfferFrame o;
  o.networkId = 1;
  o.key = kKey;
  std::snprintf(o.name, sizeof o.name, "%s", "ABCDEFGHIJKL");  // exactly 12
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = encode(o, buf, sizeof buf);
  buf[kHeaderSize + 19 + 2] = 0x07;  // control character in the name
  resign(buf, n, kOpenKey);
  PairOfferFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, d));
  TEST_ASSERT_EQUAL_STRING("AB", d.name);
}

static void test_pair_request_and_accept_roundtrip() {
  PairRequestFrame r;
  r.mac = {1, 2, 3, 4, 5, 6};
  r.networkId = 4242;
  r.receiverId = 9;
  r.firmwareVersion = 0x0008;
  std::uint8_t buf[kMaxFrameSize];
  std::size_t n = encode(r, buf, sizeof buf);
  TEST_ASSERT_EQUAL(kPairRequestFrameSize, n);
  PairRequestFrame rd;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, rd));
  TEST_ASSERT_TRUE(rd.mac == r.mac);
  TEST_ASSERT_EQUAL(4242, rd.networkId);
  TEST_ASSERT_EQUAL(9, rd.receiverId);
  TEST_ASSERT_EQUAL_HEX16(0x0008, rd.firmwareVersion);
  // A request is not an accept.
  PairAcceptFrame ad;
  TEST_ASSERT_EQUAL(DecodeResult::WrongType, decode(buf, n, ad));

  PairAcceptFrame a;
  a.targetMac = r.mac;
  a.networkId = 4242;
  n = encode(a, buf, sizeof buf);
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, ad));
  TEST_ASSERT_TRUE(ad.targetMac == r.mac);
  TEST_ASSERT_EQUAL(4242, ad.networkId);
}

static void test_key_hex() {
  const std::string hex = keyToHex(kKey);
  TEST_ASSERT_EQUAL_STRING("0102030405060708090a0b0c0d0e0f10", hex.c_str());
  NetworkKey k{};
  TEST_ASSERT_TRUE(keyFromHex("0102030405060708090A0B0C0D0E0F10", k));
  TEST_ASSERT_TRUE(k == kKey);
  TEST_ASSERT_FALSE(keyFromHex("0102", k));
  TEST_ASSERT_FALSE(keyFromHex("zz02030405060708090a0b0c0d0e0f10", k));
  TEST_ASSERT_TRUE(isZeroKey(NetworkKey{}));
  TEST_ASSERT_FALSE(isZeroKey(kKey));
}

static void test_tally_stamp_roundtrip_and_old_layout() {
  TallyFrame f;
  f.header.networkId = 9;
  f.setState(3, TallyState::Program);
  std::uint8_t buf[kMaxFrameSize];
  // Without a stamp the frame stays byte for byte as in protocol 3.
  TEST_ASSERT_EQUAL(kTallyFrameSize, encode(f, buf, sizeof buf, kKey));
  f.hasStamp = true;
  f.stamp = 0xA1B2;
  const std::size_t n = encode(f, buf, sizeof buf, kKey);
  TEST_ASSERT_EQUAL(kTallyFrameSize + kTallyStampSize, n);
  TEST_ASSERT_EQUAL(kTallyPayloadSize + 2, buf[8]);
  TallyFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 9, d, kKey));
  TEST_ASSERT_TRUE(d.hasStamp);
  TEST_ASSERT_EQUAL_HEX16(0xA1B2, d.stamp);
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Program), static_cast<int>(d.stateFor(3)));
  TEST_ASSERT_EQUAL(0, encode(f, buf, kTallyFrameSize, kKey));  // too small for the stamp

  f.hasStamp = false;
  const std::size_t m = encode(f, buf, sizeof buf, kKey);
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, m, 9, d, kKey));
  TEST_ASSERT_FALSE(d.hasStamp);
}

static void test_status_extension_roundtrip() {
  StatusFrame s;
  s.header.networkId = 9;
  s.receiverId = 5;
  s.flags = StatusFrame::kFlagWifi;
  std::uint8_t buf[kMaxFrameSize];
  TEST_ASSERT_EQUAL(kStatusFrameSize, encode(s, buf, sizeof buf, kKey));  // 0.11 layout
  StatusFrame d;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, kStatusFrameSize, 9, d, kKey));
  TEST_ASSERT_FALSE(d.hasExtension);

  s.hasExtension = true;
  s.mac = {1, 2, 3, 4, 5, 6};
  const std::size_t n1 = encode(s, buf, sizeof buf, kKey);
  TEST_ASSERT_EQUAL(kStatusFrameSize + kStatusExtensionSize, n1);
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n1, 9, d, kKey));
  TEST_ASSERT_TRUE(d.hasExtension);
  TEST_ASSERT_FALSE(d.hasEcho);
  TEST_ASSERT_TRUE(d.mac == s.mac);
  TEST_ASSERT_TRUE(d.flags & StatusFrame::kFlagWifi);

  s.hasEcho = true;
  s.echoStamp = 0x1234;
  s.echoAgeMs = 87;
  const std::size_t n2 = encode(s, buf, sizeof buf, kKey);
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n2, 9, d, kKey));
  TEST_ASSERT_TRUE(d.hasEcho);
  TEST_ASSERT_EQUAL_HEX16(0x1234, d.echoStamp);
  TEST_ASSERT_EQUAL(87, d.echoAgeMs);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc16_known_vector);
  RUN_TEST(test_tally_frame_size_fits_espnow);
  RUN_TEST(test_tally_roundtrip_all_slots);
  RUN_TEST(test_tally_wire_layout);
  RUN_TEST(test_state_for_out_of_range_is_off);
  RUN_TEST(test_decode_rejects_corruption);
  RUN_TEST(test_reserved_state_value_decodes_as_off);
  RUN_TEST(test_decode_wrong_type);
  RUN_TEST(test_status_roundtrip);
  RUN_TEST(test_command_roundtrip);
  RUN_TEST(test_encode_rejects_small_buffer);
  RUN_TEST(test_hmac_sha256_rfc4231_case2);
  RUN_TEST(test_signature_needs_the_right_key);
  RUN_TEST(test_pair_offer_roundtrip);
  RUN_TEST(test_pair_offer_name_is_sanitized);
  RUN_TEST(test_pair_request_and_accept_roundtrip);
  RUN_TEST(test_key_hex);
  RUN_TEST(test_tally_stamp_roundtrip_and_old_layout);
  RUN_TEST(test_status_extension_roundtrip);
  return UNITY_END();
}
