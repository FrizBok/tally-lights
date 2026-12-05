#include <unity.h>

#include "hub_core.h"
#include "receiver_controller.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static const NetworkKey kKey = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6};
static const MacAddress kMacA = {0x24, 0x6F, 0x28, 0, 0, 1};
static const MacAddress kMacB = {0x24, 0x6F, 0x28, 0, 0, 2};
static const Endpoint kA{0x0A4D0015, 7468};  // 10.77.0.21
static const Endpoint kB{0x0A4D0016, 7468};

static BridgeConfig hubConfig() {
  BridgeConfig c = BridgeConfig::defaults();
  c.networkId = 4711;
  c.key = kKey;
  c.name = "PC-Hub";
  return c;
}

static ReceiverSettings tallySettings(ReceiverId id) {
  ReceiverSettings s;
  s.id = id;
  s.networkId = 4711;
  s.key = kKey;
  s.link = LinkMode::Wifi;
  return s;
}

// Lets a receiver controller send its first status frame to the hub.
static void announce(HubCore& hub, ReceiverController& rc, const Endpoint& from, std::uint32_t& t,
                     std::vector<OutDatagram>& out) {
  std::uint8_t buf[kMaxFrameSize];
  for (std::uint32_t end = t + 2500; t < end; ++t) {
    const std::size_t n = rc.pollStatus(t, buf, sizeof buf);
    if (n > 0) {
      hub.onDatagram(from, buf, n, t, out);
      return;
    }
  }
  TEST_FAIL_MESSAGE("no status frame");
}

static SourceSnapshot programOn(int input) {
  SourceSnapshot s;
  s.connected = true;
  s.inputTally.assign(41, TallyState::Off);
  s.inputTally[input] = TallyState::Program;
  return s;
}

static void test_tally_goes_only_to_known_receivers_by_unicast() {
  HubCore hub(hubConfig());
  std::vector<OutDatagram> out;
  hub.poll(0, out);
  TEST_ASSERT_EQUAL(0, out.size());  // nobody known yet

  ReceiverController a(tallySettings(1), kMacA), b(tallySettings(2), kMacB);
  std::uint32_t t = 10;
  announce(hub, a, kA, t, out);
  announce(hub, b, kB, t, out);
  TEST_ASSERT_EQUAL(2, hub.receivers().all().size());
  Endpoint e;
  TEST_ASSERT_TRUE(hub.endpointOf(kMacB, t, e));
  TEST_ASSERT_TRUE(e == kB);

  hub.setSnapshot(programOn(2));
  out.clear();
  hub.poll(t, out);
  TEST_ASSERT_EQUAL(2, out.size());
  for (const auto& d : out) {
    TEST_ASSERT_FALSE(d.broadcast);
    a.onRadioFrame(d.data.data(), d.data.size(), -50, t);
    b.onRadioFrame(d.data.data(), d.data.size(), -50, t);
  }
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Off), static_cast<int>(a.display(t).state));
  TEST_ASSERT_EQUAL(static_cast<int>(TallyState::Program), static_cast<int>(b.display(t).state));

  // Burst of three on a change, then every 100 ms.
  out.clear();
  hub.poll(t + 5, out);
  hub.poll(t + 10, out);
  TEST_ASSERT_EQUAL(4, out.size());
  out.clear();
  hub.poll(t + 50, out);
  TEST_ASSERT_EQUAL(0, out.size());
  hub.poll(t + 110, out);
  TEST_ASSERT_EQUAL(2, out.size());

  // A receiver that stops reporting gets nothing after 10 s.
  out.clear();
  std::uint32_t later = t + 9000;
  announce(hub, a, kA, later, out);  // only A reports again
  out.clear();
  hub.poll(t + HubCore::kEndpointTimeoutMs + 500, out);
  TEST_ASSERT_EQUAL(1, out.size());
  TEST_ASSERT_TRUE(out[0].to == kA);
}

static void test_echo_gives_latency() {
  HubCore hub(hubConfig());
  ReceiverController a(tallySettings(1), kMacA);
  std::vector<OutDatagram> out;
  std::uint32_t t = 10;
  announce(hub, a, kA, t, out);
  out.clear();
  hub.poll(t, out);
  TEST_ASSERT_EQUAL(1, out.size());
  // Arrives 30 ms later at the receiver.
  a.onRadioFrame(out[0].data.data(), out[0].data.size(), -50, t + 30);
  std::uint32_t t2 = t + 30;
  out.clear();
  announce(hub, a, kA, t2, out);
  // Status itself travels instantly in this test: the round trip is the 30 ms.
  TEST_ASSERT_EQUAL(30, hub.receivers().find(kMacA)->latencyMs);
}

static void test_status_from_other_network_is_ignored() {
  HubCore hub(hubConfig());
  ReceiverSettings s = tallySettings(1);
  s.key[0] ^= 1;  // wrong key
  ReceiverController a(s, kMacA);
  std::vector<OutDatagram> out;
  std::uint32_t t = 10;
  announce(hub, a, kA, t, out);
  TEST_ASSERT_EQUAL(0, hub.receivers().all().size());
}

static void test_pairing_over_udp() {
  HubCore hub(hubConfig());
  std::vector<OutDatagram> out;
  bool recognized = false;
  TEST_ASSERT_TRUE(hub.command("pair", 0, out, recognized).empty());
  TEST_ASSERT_TRUE(recognized);

  ReceiverSettings fresh;
  fresh.id = 3;
  fresh.link = LinkMode::Wifi;
  ReceiverController rc(fresh, kMacA);
  rc.startPairing(0);
  std::uint8_t buf[kMaxFrameSize];
  bool paired = false;
  for (std::uint32_t t = 0; t < 10000 && !paired; ++t) {
    out.clear();
    hub.poll(t, out);
    rc.poll(t);
    for (const auto& d : out) {
      if (d.broadcast) rc.onRadioFrame(d.data.data(), d.data.size(), -50, t);
    }
    const std::size_t n = rc.pollStatus(t, buf, sizeof buf);
    if (n > 0) {
      std::vector<OutDatagram> replies;
      hub.onDatagram(kA, buf, n, t, replies);
      for (const auto& r : replies) {
        TEST_ASSERT_FALSE(r.broadcast);
        TEST_ASSERT_TRUE(r.to == kA);
        rc.onRadioFrame(r.data.data(), r.data.size(), -50, t);
      }
    }
    paired = rc.paired();
  }
  TEST_ASSERT_TRUE(paired);
  TEST_ASSERT_EQUAL(4711, rc.settings().networkId);
  TEST_ASSERT_TRUE(rc.settings().key == kKey);
}

static void test_commands_reach_the_receiver() {
  HubCore hub(hubConfig());
  ReceiverController a(tallySettings(1), kMacA);
  std::vector<OutDatagram> out;
  std::uint32_t t = 10;
  announce(hub, a, kA, t, out);
  out.clear();
  bool recognized = false;
  TEST_ASSERT_TRUE(hub.command("renumber 1 5", t, out, recognized).empty());
  TEST_ASSERT_EQUAL(2, out.size());
  TEST_ASSERT_TRUE(out[0].to == kA);
  a.onRadioFrame(out[0].data.data(), out[0].data.size(), -50, t);
  TEST_ASSERT_EQUAL(5, a.settings().id);

  TEST_ASSERT_FALSE(hub.command("identify 9", t, out, recognized).empty());  // nobody has 9
  hub.command("source atem 1.2.3.4", t, out, recognized);
  TEST_ASSERT_FALSE(recognized);
}

static void test_standby_sends_nothing() {
  HubCore hub(hubConfig());
  ReceiverController a(tallySettings(1), kMacA);
  std::vector<OutDatagram> out;
  std::uint32_t t = 10;
  announce(hub, a, kA, t, out);
  hub.setStandby(true);
  out.clear();
  for (std::uint32_t x = t; x < t + 500; ++x) hub.poll(x, out);
  TEST_ASSERT_EQUAL(0, out.size());
}

static void test_bank_from_config() {
  BridgeConfig c = hubConfig();
  applyConfigLine(c, "bank 2");
  HubCore hub(c);
  TEST_ASSERT_EQUAL(2, hub.frame().bank);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_tally_goes_only_to_known_receivers_by_unicast);
  RUN_TEST(test_echo_gives_latency);
  RUN_TEST(test_status_from_other_network_is_ignored);
  RUN_TEST(test_pairing_over_udp);
  RUN_TEST(test_commands_reach_the_receiver);
  RUN_TEST(test_standby_sends_nothing);
  RUN_TEST(test_bank_from_config);
  return UNITY_END();
}
