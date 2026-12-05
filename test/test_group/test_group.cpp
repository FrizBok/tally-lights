#include <unity.h>

#include "station_group.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static std::uint32_t ip(const char* text) {
  std::uint32_t v = 0;
  TEST_ASSERT_TRUE(parseIp(text, v));
  return v;
}

static PeerStation peer(const char* addr, std::uint8_t bank, bool bankAuto, std::uint8_t channel,
                        SourceType type = SourceType::Atem, const char* host = "192.168.10.240") {
  PeerStation p;
  p.ip = ip(addr);
  p.bank = bank;
  p.bankAuto = bankAuto;
  p.channel = channel;
  p.sourceType = type;
  p.sourceHost = host;
  return p;
}

static SourceConfig atem() {
  SourceConfig s;
  s.type = SourceType::Atem;
  s.host = "192.168.10.240";
  return s;
}

static void test_ip_text() {
  TEST_ASSERT_EQUAL_HEX32(0xC0A80A05, ip("192.168.10.5"));
  TEST_ASSERT_EQUAL_STRING("192.168.10.5", ipToString(0xC0A80A05).c_str());
  std::uint32_t v;
  TEST_ASSERT_FALSE(parseIp("192.168.10", v));
  TEST_ASSERT_FALSE(parseIp("192.168.10.256", v));
  TEST_ASSERT_FALSE(parseIp("192.168.10.5x", v));
}

static void test_same_mixer_only() {
  const SourceConfig own = atem();
  TEST_ASSERT_TRUE(sameMixer(own, SourceType::Atem, "192.168.10.240"));
  TEST_ASSERT_FALSE(sameMixer(own, SourceType::Atem, "192.168.10.241"));
  TEST_ASSERT_FALSE(sameMixer(own, SourceType::Vmix, "192.168.10.240"));
  SourceConfig named;
  named.type = SourceType::Obs;
  named.host = "Regie-PC.local";
  TEST_ASSERT_TRUE(sameMixer(named, SourceType::Obs, "regie-pc.local"));
  TEST_ASSERT_FALSE(sameMixer(SourceConfig{}, SourceType::None, ""));

  const std::vector<PeerStation> all = {
      peer("192.168.10.11", 2, true, 6),
      peer("192.168.10.12", 1, true, 1, SourceType::Atem, "192.168.20.240"),  // other room
      peer("192.168.10.10", 1, true, 1),                                      // own entry
  };
  const auto group = groupPeers(own, ip("192.168.10.10"), all);
  TEST_ASSERT_EQUAL(1, group.size());
  TEST_ASSERT_EQUAL_HEX32(ip("192.168.10.11"), group[0].ip);
}

static void test_auto_bank() {
  // First start alone: bank 1.
  TEST_ASSERT_EQUAL(1, chooseBank(0, 0, ip("10.0.0.5"), {}));
  // First start next to a station on bank 1: bank 2.
  TEST_ASSERT_EQUAL(2, chooseBank(0, 0, ip("10.0.0.5"), {peer("10.0.0.9", 1, true, 1)}));
  // Both came up on bank 1: the lower IP keeps it, the higher one moves.
  TEST_ASSERT_EQUAL(1, chooseBank(0, 1, ip("10.0.0.5"), {peer("10.0.0.9", 1, true, 1)}));
  TEST_ASSERT_EQUAL(2, chooseBank(0, 1, ip("10.0.0.9"), {peer("10.0.0.5", 1, true, 1)}));
  // A fixed peer wins even against a lower IP.
  TEST_ASSERT_EQUAL(2, chooseBank(0, 1, ip("10.0.0.1"), {peer("10.0.0.9", 1, false, 1)}));
  // Sticky: bank 2 stays when bank 1 goes away.
  TEST_ASSERT_EQUAL(2, chooseBank(0, 2, ip("10.0.0.9"), {}));
  // A fixed bank is kept, even if it collides.
  const std::vector<PeerStation> g = {peer("10.0.0.2", 1, false, 1), peer("10.0.0.9", 3, true, 11)};
  TEST_ASSERT_EQUAL(1, chooseBank(1, 2, ip("10.0.0.5"), g));
  TEST_ASSERT_TRUE(bankConflict(1, g));
  TEST_ASSERT_FALSE(bankConflict(2, g));
}

static void test_more_stations_than_banks() {
  const std::vector<PeerStation> g = {peer("10.0.0.1", 1, true, 1), peer("10.0.0.2", 2, true, 6),
                                      peer("10.0.0.3", 3, true, 11)};
  TEST_ASSERT_EQUAL(kMaxBanks, chooseBank(0, 0, ip("10.0.0.4"), g));
  TEST_ASSERT_TRUE(bankConflict(kMaxBanks, g));
}

static void test_channel_moves_for_higher_bank() {
  const std::vector<PeerStation> g = {peer("10.0.0.5", 1, true, 6)};
  // Bank 2 on the channel of bank 1 moves to a free one of 1/6/11.
  TEST_ASSERT_EQUAL(1, groupChannel(6, 2, ip("10.0.0.9"), g));
  // Bank 1 keeps its channel.
  TEST_ASSERT_EQUAL(6, groupChannel(6, 1, ip("10.0.0.1"), {peer("10.0.0.9", 2, true, 6)}));
  // Different channels: nothing to do.
  TEST_ASSERT_EQUAL(11, groupChannel(11, 2, ip("10.0.0.9"), g));
  // Bank 3 avoids both peers.
  const std::vector<PeerStation> two = {peer("10.0.0.5", 1, true, 1), peer("10.0.0.6", 2, true, 6)};
  TEST_ASSERT_EQUAL(11, groupChannel(1, 3, ip("10.0.0.9"), two));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_ip_text);
  RUN_TEST(test_same_mixer_only);
  RUN_TEST(test_auto_bank);
  RUN_TEST(test_more_stations_than_banks);
  RUN_TEST(test_channel_moves_for_higher_bank);
  return UNITY_END();
}
