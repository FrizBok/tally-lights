#include <unity.h>

#include <cstdio>

#include "pairing.h"
#include "receiver_controller.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static const MacAddress kMac = {0x24, 0x6F, 0x28, 0x01, 0x02, 0x03};
static const NetworkKey kKeyA = {0xA1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
static const NetworkKey kKeyB = {0xB1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

static std::size_t offerFrame(std::uint8_t* buf, std::uint16_t net, std::uint8_t channel,
                              const NetworkKey& key, const char* name) {
  PairOfferFrame o;
  o.networkId = net;
  o.channel = channel;
  o.key = key;
  std::snprintf(o.name, sizeof o.name, "%s", name);
  return encode(o, buf, kMaxFrameSize);
}

static std::size_t tallyFrame(std::uint8_t* buf, std::uint16_t net, const NetworkKey& key,
                              ReceiverId id, TallyState st, std::uint16_t seq) {
  TallyFrame f;
  f.header.networkId = net;
  f.header.sequence = seq;
  f.flags = TallyFrame::kFlagSourceConnected;
  f.setState(id, st);
  return encode(f, buf, kMaxFrameSize, key);
}

// --- Station side ----------------------------------------------------------

static void test_window_opens_for_60s_and_paces_offers() {
  PairingWindow w;
  TEST_ASSERT_FALSE(w.isOpen(0));
  TEST_ASSERT_FALSE(w.offerDue(0));
  w.open(1000);
  TEST_ASSERT_TRUE(w.isOpen(1000));
  TEST_ASSERT_TRUE(w.offerDue(1000));
  TEST_ASSERT_FALSE(w.offerDue(1050));
  TEST_ASSERT_TRUE(w.offerDue(1100));
  TEST_ASSERT_EQUAL(30000, w.remainingMs(31000));
  TEST_ASSERT_TRUE(w.isOpen(60999));
  TEST_ASSERT_FALSE(w.isOpen(61000));
  TEST_ASSERT_FALSE(w.offerDue(61000));
}

static void test_window_accepts_only_own_network_while_open() {
  PairingWindow w;
  PairRequestFrame r;
  r.mac = kMac;
  r.networkId = 500;
  r.receiverId = 3;
  PairAcceptFrame a;
  TEST_ASSERT_FALSE(w.onRequest(r, 500, 0, a));  // closed
  w.open(0);
  TEST_ASSERT_FALSE(w.onRequest(r, 501, 10, a));  // other station
  TEST_ASSERT_TRUE(w.onRequest(r, 500, 20, a));
  TEST_ASSERT_TRUE(a.targetMac == kMac);
  TEST_ASSERT_EQUAL(500, a.networkId);
  // Repeated requests are listed once.
  TEST_ASSERT_TRUE(w.onRequest(r, 500, 320, a));
  TEST_ASSERT_EQUAL(1, w.events().size());
  TEST_ASSERT_EQUAL(3, w.events()[0].receiverId);
  w.close();
  TEST_ASSERT_FALSE(w.onRequest(r, 500, 400, a));
}

static void test_offer_carries_station_data() {
  PairingWindow w;
  const PairOfferFrame o = w.offer(77, 6, kKeyA, "Station mit langem Namen");
  TEST_ASSERT_EQUAL(77, o.networkId);
  TEST_ASSERT_EQUAL(6, o.channel);
  TEST_ASSERT_TRUE(o.key == kKeyA);
  TEST_ASSERT_EQUAL_STRING("Station mit ", o.name);  // cut to 12
}

// --- Receiver side ---------------------------------------------------------

static void test_client_sweeps_all_channels() {
  PairingClient c;
  TEST_ASSERT_EQUAL(0, c.channel(0));
  c.start(0);
  TEST_ASSERT_EQUAL(1, c.channel(0));
  TEST_ASSERT_EQUAL(2, c.channel(250));
  TEST_ASSERT_EQUAL(13, c.channel(12 * 250));
  TEST_ASSERT_EQUAL(1, c.channel(13 * 250));
}

static void test_client_picks_strongest_station_after_a_sweep() {
  PairingClient c;
  c.start(0);
  std::uint8_t buf[kMaxFrameSize];
  PairOfferFrame weak, strong;
  decode(buf, offerFrame(buf, 100, 1, kKeyA, "Weit"), weak);
  decode(buf, offerFrame(buf, 200, 11, kKeyB, "Nah"), strong);
  c.onOffer(weak, -80, 100);
  c.onOffer(strong, -45, 2600);
  c.poll(3000);
  TEST_ASSERT_EQUAL(static_cast<int>(PairingClient::State::Searching), static_cast<int>(c.state()));
  c.poll(PairingClient::kSweepMs);
  TEST_ASSERT_EQUAL(static_cast<int>(PairingClient::State::Joining), static_cast<int>(c.state()));
  TEST_ASSERT_EQUAL(200, c.station().networkId);
  TEST_ASSERT_EQUAL(11, c.channel(PairingClient::kSweepMs));
}

static void test_client_ignores_invalid_offers_and_times_out() {
  PairingClient c;
  c.start(0);
  std::uint8_t buf[kMaxFrameSize];
  PairOfferFrame noKey, badChannel;
  decode(buf, offerFrame(buf, 100, 1, NetworkKey{}, "x"), noKey);
  decode(buf, offerFrame(buf, 100, 14, kKeyA, "x"), badChannel);
  c.onOffer(noKey, -40, 10);
  c.onOffer(badChannel, -40, 20);
  c.poll(PairingClient::kSweepMs);
  TEST_ASSERT_EQUAL(static_cast<int>(PairingClient::State::Searching), static_cast<int>(c.state()));
  TEST_ASSERT_EQUAL(60, c.secondsLeft(0));
  c.poll(PairingClient::kTimeoutMs);
  TEST_ASSERT_EQUAL(static_cast<int>(PairingClient::State::Failed), static_cast<int>(c.state()));
  c.poll(PairingClient::kTimeoutMs + PairingClient::kResultShownMs);
  TEST_ASSERT_EQUAL(static_cast<int>(PairingClient::State::Idle), static_cast<int>(c.state()));
}

static void test_client_searches_again_without_answer() {
  PairingClient c;
  c.start(0);
  std::uint8_t buf[kMaxFrameSize];
  PairOfferFrame o;
  decode(buf, offerFrame(buf, 100, 6, kKeyA, "A"), o);
  c.onOffer(o, -50, 100);
  c.poll(PairingClient::kSweepMs);
  const std::uint32_t joined = PairingClient::kSweepMs;
  TEST_ASSERT_TRUE(c.pollRequest(joined, kMac, 1, buf, sizeof buf) > 0);
  TEST_ASSERT_EQUAL(0, c.pollRequest(joined + 100, kMac, 1, buf, sizeof buf));
  TEST_ASSERT_TRUE(c.pollRequest(joined + 300, kMac, 1, buf, sizeof buf) > 0);
  c.poll(joined + PairingClient::kJoinTimeoutMs);
  TEST_ASSERT_EQUAL(static_cast<int>(PairingClient::State::Searching), static_cast<int>(c.state()));
}

// --- Receiver and station together ----------------------------------------

static void holdButton(ReceiverController& rc, std::uint32_t fromMs, std::uint32_t forMs) {
  for (std::uint32_t t = fromMs; t <= fromMs + forMs; t += 50) rc.onButton(true, t);
  rc.onButton(false, fromMs + forMs + 50);
}

static void test_receiver_pairs_with_station_by_holding_the_button() {
  ReceiverSettings s;
  s.id = 3;
  ReceiverController rc(s, kMac);
  TEST_ASSERT_FALSE(rc.paired());
  TEST_ASSERT_TRUE(rc.display(0).mode == DisplayModel::Mode::Unpaired);
  std::uint8_t buf[kMaxFrameSize];
  TEST_ASSERT_EQUAL(0, rc.pollStatus(0, buf, sizeof buf));  // unpaired: silent

  holdButton(rc, 0, ReceiverController::kPairHoldMs);
  TEST_ASSERT_TRUE(rc.pairingActive());
  std::uint32_t now = ReceiverController::kPairHoldMs + 50;
  TEST_ASSERT_TRUE(rc.display(now).mode == DisplayModel::Mode::Pairing);
  TEST_ASSERT_FALSE(rc.display(now).mode == DisplayModel::Mode::SelectId);
  TEST_ASSERT_TRUE(rc.leds(now).front == color::kOff);

  // Station on channel 6 with an open window; the receiver hears it while
  // its sweep passes channel 6.
  PairingWindow station;
  station.open(now);
  const PairOfferFrame offer = station.offer(4321, 6, kKeyA, "Regie");
  std::size_t n = encode(offer, buf, sizeof buf);
  rc.onRadioFrame(buf, n, -55, now + 1300);
  rc.poll(now + 1300);
  now += PairingClient::kSweepMs;
  rc.poll(now);
  TEST_ASSERT_EQUAL(6, rc.pairingChannel(now));
  TEST_ASSERT_EQUAL_STRING("Regie", rc.display(now).stationName);

  // The receiver asks, the station accepts.
  n = rc.pollStatus(now, buf, sizeof buf);
  PairRequestFrame request;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, request));
  TEST_ASSERT_EQUAL(3, request.receiverId);
  PairAcceptFrame accept;
  TEST_ASSERT_TRUE(station.onRequest(request, 4321, now, accept));
  n = encode(accept, buf, sizeof buf);
  rc.onRadioFrame(buf, n, -55, now + 10);

  TEST_ASSERT_TRUE(rc.paired());
  TEST_ASSERT_FALSE(rc.pairingActive());
  TEST_ASSERT_EQUAL(4321, rc.settings().networkId);
  TEST_ASSERT_TRUE(rc.settings().key == kKeyA);
  TEST_ASSERT_EQUAL(6, rc.takePairedChannel());
  TEST_ASSERT_EQUAL(0, rc.takePairedChannel());
  TEST_ASSERT_TRUE(rc.takeSettingsChanged());
  TEST_ASSERT_TRUE(rc.display(now + 20).mode == DisplayModel::Mode::PairResult);
  TEST_ASSERT_TRUE(rc.leds(now + 20).front == color::kWhite);  // confirmation blink

  // Tally from its station works, a second station with the same network
  // id but another key is ignored.
  now += 5000;
  rc.poll(now);
  n = tallyFrame(buf, 4321, kKeyB, 3, TallyState::Program, 1);
  rc.onRadioFrame(buf, n, -50, now);
  TEST_ASSERT_FALSE(rc.link().linkAlive(now));
  n = tallyFrame(buf, 4321, kKeyA, 3, TallyState::Program, 2);
  rc.onRadioFrame(buf, n, -50, now + 10);
  TEST_ASSERT_TRUE(rc.leds(now + 10).front == color::kRed);
  TEST_ASSERT_TRUE(rc.display(now + 10).mode == DisplayModel::Mode::Normal);

  // Status frames are signed with the station key.
  n = rc.pollStatus(now + 5000, buf, sizeof buf);
  StatusFrame status;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 4321, status, kKeyA));
}

static void test_short_press_cancels_pairing() {
  ReceiverSettings s;
  ReceiverController rc(s, kMac);
  holdButton(rc, 0, ReceiverController::kPairHoldMs);
  TEST_ASSERT_TRUE(rc.pairingActive());
  rc.onButton(true, 8000);
  rc.onButton(false, 8100);
  TEST_ASSERT_FALSE(rc.pairingActive());
  TEST_ASSERT_EQUAL(96, rc.settings().brightness);  // no brightness change
}

static void test_shorter_hold_still_selects_number() {
  ReceiverSettings s;
  ReceiverController rc(s, kMac);
  holdButton(rc, 0, 2000);
  TEST_ASSERT_FALSE(rc.pairingActive());
  TEST_ASSERT_TRUE(rc.display(2100).mode == DisplayModel::Mode::SelectId);
}

static void test_unpair_command_forgets_station() {
  ReceiverSettings s;
  s.id = 2;
  s.networkId = 900;
  s.key = kKeyA;
  ReceiverController rc(s, kMac);
  CommandFrame c;
  c.header.networkId = 900;
  c.targetMac = kMac;
  c.command = CommandType::Unpair;
  std::uint8_t buf[kMaxFrameSize];
  // Unsigned command: ignored.
  std::size_t n = encode(c, buf, sizeof buf);
  rc.onRadioFrame(buf, n, -50, 10);
  TEST_ASSERT_TRUE(rc.paired());
  n = encode(c, buf, sizeof buf, kKeyA);
  rc.onRadioFrame(buf, n, -50, 20);
  TEST_ASSERT_FALSE(rc.paired());
  TEST_ASSERT_TRUE(isZeroKey(rc.settings().key));
  TEST_ASSERT_TRUE(rc.takeSettingsChanged());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_window_opens_for_60s_and_paces_offers);
  RUN_TEST(test_window_accepts_only_own_network_while_open);
  RUN_TEST(test_offer_carries_station_data);
  RUN_TEST(test_client_sweeps_all_channels);
  RUN_TEST(test_client_picks_strongest_station_after_a_sweep);
  RUN_TEST(test_client_ignores_invalid_offers_and_times_out);
  RUN_TEST(test_client_searches_again_without_answer);
  RUN_TEST(test_receiver_pairs_with_station_by_holding_the_button);
  RUN_TEST(test_short_press_cancels_pairing);
  RUN_TEST(test_shorter_hold_still_selects_number);
  RUN_TEST(test_unpair_command_forgets_station);
  return UNITY_END();
}
