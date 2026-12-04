#include <unity.h>

#include <cstring>

#include "radio_protocol.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static void test_crc16_known_vector() {
  const char* s = "123456789";
  TEST_ASSERT_EQUAL_HEX16(0x29B1, crc16(reinterpret_cast<const std::uint8_t*>(s), 9));
}

static void test_tally_frame_size_fits_espnow() {
  TEST_ASSERT_EQUAL(22, kTallyFrameSize);  // 9 header + 11 payload + 2 crc
  TEST_ASSERT_TRUE(kTallyFrameSize <= kMaxFrameSize);
  TEST_ASSERT_TRUE(kStatusFrameSize <= kMaxFrameSize);
  TEST_ASSERT_TRUE(kCommandFrameSize <= kMaxFrameSize);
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
  f.setState(40, TallyState::Program);  // bits 6-7 of byte 9 -> 0b10
  std::uint8_t buf[kMaxFrameSize];
  encode(f, buf, sizeof buf);
  const std::uint8_t expectedHeader[] = {'T', 'L', 1, 1, 0x02, 0x01, 0x04, 0x03, 11};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expectedHeader, buf, sizeof expectedHeader);
  TEST_ASSERT_EQUAL_HEX8(0x00, buf[9]);  // flags
  TEST_ASSERT_EQUAL_HEX8(0x06, buf[10]);
  TEST_ASSERT_EQUAL_HEX8(0x80, buf[19]);
}

static void test_state_for_out_of_range_is_off() {
  TallyFrame f;
  f.states.fill(TallyState::Program);
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Off), static_cast<int>(f.stateFor(0)));
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Off), static_cast<int>(f.stateFor(41)));
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Program), static_cast<int>(f.stateFor(40)));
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
  const std::uint16_t crc = crc16(buf, n - 2);
  buf[n - 2] = crc & 0xFF;
  buf[n - 1] = crc >> 8;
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
  return UNITY_END();
}
