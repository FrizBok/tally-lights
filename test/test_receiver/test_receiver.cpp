#include <unity.h>

#include "channel_scanner.h"
#include "receiver_controller.h"
#include "receiver_registry.h"

using namespace tally;

void setUp() {}
void tearDown() {}

#define ASSERT_STATE(expected, actual) \
  TEST_ASSERT_EQUAL_STRING(toString(expected), toString(actual))

static const MacAddress kMac = {0x24, 0x6F, 0x28, 0x01, 0x02, 0x03};
static const MacAddress kOtherMac = {0x24, 0x6F, 0x28, 0x01, 0x02, 0x04};

static ReceiverSettings settingsWithId(ReceiverId id) {
  ReceiverSettings s;
  s.id = id;
  s.networkId = 7;
  return s;
}

static std::size_t tallyFrame(std::uint8_t* buf, ReceiverId id, TallyState st, std::uint16_t seq,
                              bool connected = true, std::uint16_t network = 7) {
  TallyFrame f;
  f.header.networkId = network;
  f.header.sequence = seq;
  f.flags = connected ? TallyFrame::kFlagSourceConnected : 0;
  f.setState(id, st);
  return encode(f, buf, kMaxFrameSize);
}

static std::size_t commandFrame(std::uint8_t* buf, const MacAddress& mac, CommandType type,
                                std::uint8_t arg) {
  CommandFrame c;
  c.header.networkId = 7;
  c.targetMac = mac;
  c.command = type;
  c.argument = arg;
  return encode(c, buf, kMaxFrameSize);
}

static void test_battery_curve() {
  TEST_ASSERT_EQUAL(0, batteryPercentFromMillivolts(3200));
  TEST_ASSERT_EQUAL(50, batteryPercentFromMillivolts(3800));
  TEST_ASSERT_EQUAL(57, batteryPercentFromMillivolts(3850));
  TEST_ASSERT_EQUAL(100, batteryPercentFromMillivolts(4250));
}

static void test_shows_own_slot_only() {
  ReceiverController rc(settingsWithId(3), kMac);
  std::uint8_t buf[kMaxFrameSize];
  // No frame yet: link lost, front dark.
  TEST_ASSERT_TRUE(rc.leds(0).front == color::kOff);
  TEST_ASSERT_TRUE(rc.display(0).mode == DisplayModel::Mode::NoSignal);

  std::size_t n = tallyFrame(buf, 3, TallyState::Program, 1);
  rc.onRadioFrame(buf, n, -60, 100);
  TEST_ASSERT_TRUE(rc.leds(100).front == color::kRed);
  TEST_ASSERT_TRUE(rc.display(100).mode == DisplayModel::Mode::Normal);
  TEST_ASSERT_EQUAL(-60, rc.display(100).rssi);

  n = tallyFrame(buf, 4, TallyState::Program, 2);  // someone else on air
  rc.onRadioFrame(buf, n, -60, 200);
  TEST_ASSERT_TRUE(rc.leds(200).front == color::kOff);
  TEST_ASSERT_TRUE(rc.leds(200).back == color::kOff);
}

static void test_ignores_other_network_and_garbage() {
  ReceiverController rc(settingsWithId(1), kMac);
  std::uint8_t buf[kMaxFrameSize];
  std::size_t n = tallyFrame(buf, 1, TallyState::Program, 1, true, 99);
  rc.onRadioFrame(buf, n, -50, 10);
  TEST_ASSERT_FALSE(rc.link().linkAlive(10));
  n = tallyFrame(buf, 1, TallyState::Program, 1);
  buf[12] ^= 0xFF;
  rc.onRadioFrame(buf, n, -50, 10);
  TEST_ASSERT_FALSE(rc.link().linkAlive(10));
}

static void test_link_lost_after_two_seconds() {
  ReceiverController rc(settingsWithId(1), kMac);
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = tallyFrame(buf, 1, TallyState::Program, 1);
  rc.onRadioFrame(buf, n, -50, 1000);
  TEST_ASSERT_TRUE(rc.leds(2999).front == color::kRed);
  TEST_ASSERT_TRUE(rc.leds(3000).front == color::kOff);
  TEST_ASSERT_TRUE(rc.display(3000).mode == DisplayModel::Mode::NoSignal);
}

static void test_source_lost_shows_amber() {
  ReceiverController rc(settingsWithId(1), kMac);
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = tallyFrame(buf, 1, TallyState::Program, 1, false);
  rc.onRadioFrame(buf, n, -50, 0);
  TEST_ASSERT_TRUE(rc.leds(100).back == color::kAmber);
  TEST_ASSERT_TRUE(rc.leds(100).front == color::kOff);
}

static void test_commands_for_own_mac_only() {
  ReceiverController rc(settingsWithId(1), kMac);
  std::uint8_t buf[kMaxFrameSize];
  std::size_t n = commandFrame(buf, kOtherMac, CommandType::SetReceiverId, 9);
  rc.onRadioFrame(buf, n, -50, 0);
  TEST_ASSERT_EQUAL(1, rc.settings().id);
  TEST_ASSERT_FALSE(rc.takeSettingsChanged());

  n = commandFrame(buf, kMac, CommandType::SetReceiverId, 9);
  rc.onRadioFrame(buf, n, -50, 0);
  TEST_ASSERT_EQUAL(9, rc.settings().id);
  TEST_ASSERT_TRUE(rc.takeSettingsChanged());

  n = commandFrame(buf, kMac, CommandType::SetReceiverId, 41);  // invalid
  rc.onRadioFrame(buf, n, -50, 0);
  TEST_ASSERT_EQUAL(9, rc.settings().id);

  n = commandFrame(buf, kMac, CommandType::SetBrightness, 200);
  rc.onRadioFrame(buf, n, -50, 0);
  TEST_ASSERT_EQUAL(200, rc.settings().brightness);
}

static void test_identify_blinks_for_given_seconds() {
  ReceiverController rc(settingsWithId(1), kMac);
  std::uint8_t buf[kMaxFrameSize];
  const std::size_t n = commandFrame(buf, kMac, CommandType::Identify, 2);
  rc.onRadioFrame(buf, n, -50, 1000);
  TEST_ASSERT_TRUE(rc.leds(1000).front == color::kWhite);
  TEST_ASSERT_TRUE(rc.leds(3000).front == color::kOff);
  TEST_ASSERT_TRUE(rc.leds(3000).back != color::kWhite);
}

static void press(ReceiverController& rc, std::uint32_t at, std::uint32_t duration) {
  rc.onButton(true, at);
  for (std::uint32_t t = at; t < at + duration; t += 10) rc.onButton(true, t);
  rc.onButton(false, at + duration);
}

static void test_short_press_cycles_brightness() {
  ReceiverController rc(settingsWithId(1), kMac);
  TEST_ASSERT_EQUAL(96, rc.settings().brightness);
  press(rc, 0, 100);
  TEST_ASSERT_EQUAL(255, rc.settings().brightness);
  press(rc, 1000, 100);
  TEST_ASSERT_EQUAL(32, rc.settings().brightness);
  press(rc, 2000, 100);
  TEST_ASSERT_EQUAL(96, rc.settings().brightness);
  TEST_ASSERT_TRUE(rc.takeSettingsChanged());
  press(rc, 3000, 1000);  // between short and long: nothing
  TEST_ASSERT_EQUAL(96, rc.settings().brightness);
}

static void test_long_press_selects_id() {
  ReceiverController rc(settingsWithId(15), kMac);
  press(rc, 0, 1600);
  TEST_ASSERT_TRUE(rc.display(1700).mode == DisplayModel::Mode::SelectId);
  TEST_ASSERT_EQUAL(15, rc.display(1700).id);
  press(rc, 2000, 100);
  press(rc, 2500, 100);  // 16 -> wraps to 1
  TEST_ASSERT_EQUAL(1, rc.display(2700).id);
  TEST_ASSERT_EQUAL(15, rc.settings().id);  // not saved yet
  press(rc, 3000, 1600);
  TEST_ASSERT_EQUAL(1, rc.settings().id);
  TEST_ASSERT_TRUE(rc.takeSettingsChanged());
  TEST_ASSERT_FALSE(rc.display(5000).mode == DisplayModel::Mode::SelectId);
}

static void test_select_id_times_out_without_saving() {
  ReceiverController rc(settingsWithId(5), kMac);
  press(rc, 0, 1600);
  press(rc, 2000, 100);
  rc.onButton(false, 13000);
  TEST_ASSERT_FALSE(rc.display(13000).mode == DisplayModel::Mode::SelectId);
  TEST_ASSERT_EQUAL(5, rc.settings().id);
}

static void test_status_frames() {
  ReceiverController rc(settingsWithId(12), kMac);
  rc.setBattery(3900, true);
  std::uint8_t buf[kMaxFrameSize];
  std::uint32_t first = 0;
  for (std::uint32_t t = 0; t < 3000; ++t) {
    if (rc.pollStatus(t, buf, sizeof buf) > 0) {
      first = t;
      break;
    }
  }
  TEST_ASSERT_EQUAL((0x03 * 7) % 2000, first);
  TEST_ASSERT_EQUAL(0, rc.pollStatus(first + 1999, buf, sizeof buf));
  const std::size_t n = rc.pollStatus(first + 2000, buf, sizeof buf);
  StatusFrame s;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 7, s));
  TEST_ASSERT_EQUAL(12, s.receiverId);
  TEST_ASSERT_EQUAL(65, s.batteryPercent);
  TEST_ASSERT_TRUE(s.flags & StatusFrame::kFlagUsbPower);
  TEST_ASSERT_TRUE(s.flags & StatusFrame::kFlagLinkLost);  // never heard the bridge
  TEST_ASSERT_EQUAL_HEX16(kFirmwareVersion, s.firmwareVersion);
}

static void test_status_echoes_stamp_and_reports_wifi() {
  ReceiverSettings settings = settingsWithId(2);
  settings.link = LinkMode::Wifi;
  ReceiverController rc(settings, kMac);
  std::uint8_t buf[kMaxFrameSize];
  TallyFrame f;
  f.header.networkId = 7;
  f.header.sequence = 1;
  f.flags = TallyFrame::kFlagSourceConnected;
  f.hasStamp = true;
  f.stamp = 4000;
  const std::size_t fn = encode(f, buf, sizeof buf);
  rc.onRadioFrame(buf, fn, -55, 100);
  std::size_t n = 0;
  std::uint32_t t = 100;
  for (; t < 3000 && n == 0; ++t) n = rc.pollStatus(t, buf, sizeof buf);
  StatusFrame s;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 7, s));
  TEST_ASSERT_TRUE(s.hasExtension);
  TEST_ASSERT_TRUE(s.mac == kMac);
  TEST_ASSERT_TRUE(s.flags & StatusFrame::kFlagWifi);
  TEST_ASSERT_TRUE(s.hasEcho);
  TEST_ASSERT_EQUAL(4000, s.echoStamp);
  TEST_ASSERT_EQUAL(t - 1 - 100, s.echoAgeMs);

  // The sender measures the round trip without the time the echo was held.
  ReceiverRegistry reg;
  reg.onStatus(kMac, s, -60, 4000 + 25 + s.echoAgeMs);
  TEST_ASSERT_EQUAL(25, reg.find(kMac)->latencyMs);
}

static void test_espnow_status_has_no_wifi_flag_and_no_echo_without_stamp() {
  ReceiverController rc(settingsWithId(2), kMac);
  std::uint8_t buf[kMaxFrameSize];
  rc.onRadioFrame(buf, tallyFrame(buf, 2, TallyState::Off, 1), -55, 100);
  std::size_t n = 0;
  for (std::uint32_t t = 100; t < 3000 && n == 0; ++t) n = rc.pollStatus(t, buf, sizeof buf);
  StatusFrame s;
  TEST_ASSERT_EQUAL(DecodeResult::Ok, decode(buf, n, 7, s));
  TEST_ASSERT_FALSE(s.flags & StatusFrame::kFlagWifi);
  TEST_ASSERT_FALSE(s.hasEcho);
  ReceiverRegistry reg;
  reg.onStatus(kMac, s, -60, 5000);
  TEST_ASSERT_EQUAL(ReceiverInfo::kUnknownLatency, reg.find(kMac)->latencyMs);
}

static void test_full_radio_only_when_it_matters() {
  ReceiverController rc(settingsWithId(2), kMac);
  std::uint8_t buf[kMaxFrameSize];
  TEST_ASSERT_TRUE(rc.wantsFullRadio(0));  // nothing heard yet: listen
  rc.onRadioFrame(buf, tallyFrame(buf, 2, TallyState::Off, 1), -55, 100);
  TEST_ASSERT_FALSE(rc.wantsFullRadio(150));  // idle camera may doze
  rc.onRadioFrame(buf, tallyFrame(buf, 2, TallyState::Preview, 2), -55, 200);
  TEST_ASSERT_TRUE(rc.wantsFullRadio(250));
  rc.onRadioFrame(buf, tallyFrame(buf, 2, TallyState::Program, 3), -55, 300);
  TEST_ASSERT_TRUE(rc.wantsFullRadio(350));
  rc.onRadioFrame(buf, tallyFrame(buf, 3, TallyState::Program, 4), -55, 400);  // other camera
  TEST_ASSERT_FALSE(rc.wantsFullRadio(450));
  TEST_ASSERT_TRUE(rc.wantsFullRadio(400 + 2500));  // link lost: listen again
}

static void test_registry() {
  ReceiverRegistry reg;
  StatusFrame s;
  s.receiverId = 4;
  s.batteryPercent = 80;
  TEST_ASSERT_TRUE(reg.onStatus(kMac, s, -70, 1000));
  TEST_ASSERT_TRUE(reg.onStatus(kOtherMac, s, -60, 1500));  // duplicate id!
  s.batteryPercent = 79;
  reg.onStatus(kMac, s, -71, 2000);
  TEST_ASSERT_EQUAL(2, reg.all().size());
  TEST_ASSERT_EQUAL(79, reg.find(kMac)->batteryPercent);
  TEST_ASSERT_EQUAL(2, reg.find(kMac)->statusCount);
  auto dup = reg.withId(4, 2100);
  TEST_ASSERT_EQUAL(2, dup.size());
  TEST_ASSERT_TRUE(dup[0]->mac == kMac);  // newest first
  TEST_ASSERT_EQUAL(1, reg.withId(4, 7600).size());  // other one offline
  reg.prune(2000 + 10 * 60 * 1000, 10 * 60 * 1000);
  TEST_ASSERT_EQUAL(1, reg.all().size());
}

static void test_channel_scanner_stays_while_frames_arrive() {
  ChannelScanner sc(6);
  for (std::uint32_t t = 0; t < 10000; t += 10) TEST_ASSERT_FALSE(sc.poll(t, t, true));
  TEST_ASSERT_EQUAL(6, sc.channel());
}

static void test_channel_scanner_hops_and_locks() {
  ChannelScanner sc(12);
  std::uint32_t t = 0;
  int hops = 0;
  for (; t < 3000 + 250 * 3 + 1; t += 1) hops += sc.poll(t, 0, false) ? 1 : 0;
  TEST_ASSERT_TRUE(sc.searching());
  TEST_ASSERT_EQUAL(3, hops);
  TEST_ASSERT_EQUAL(2, sc.channel());  // 12 -> 13 -> 1 -> 2
  // A frame arrives on channel 2.
  TEST_ASSERT_FALSE(sc.poll(t + 10, t + 5, true));
  TEST_ASSERT_FALSE(sc.searching());
  for (std::uint32_t u = t + 10; u < t + 2000; u += 10) TEST_ASSERT_FALSE(sc.poll(u, u, true));
  TEST_ASSERT_EQUAL(2, sc.channel());
}

// Feeds the same switch code for `ms` milliseconds in 10 ms loop steps.
static std::uint32_t holdDial(ReceiverController& rc, std::uint8_t pos, std::uint32_t from,
                              std::uint32_t ms) {
  for (std::uint32_t t = from; t <= from + ms; t += 10) rc.onDial(pos, t);
  return from + ms + 10;
}

static void test_dial_sets_number_after_settling() {
  ReceiverSettings s = settingsWithId(kUnassignedReceiver);
  ReceiverController rc(s, kMac);
  std::uint32_t t = holdDial(rc, 4, 0, 200);
  TEST_ASSERT_EQUAL(kUnassignedReceiver, rc.settings().id);  // not settled yet
  t = holdDial(rc, 4, t, 200);
  TEST_ASSERT_EQUAL(5, rc.settings().id);  // position 4 = number 5
  TEST_ASSERT_EQUAL(4, rc.settings().dialPosition);
  TEST_ASSERT_TRUE(rc.takeSettingsChanged());
  TEST_ASSERT_FALSE(rc.display(t).dialDiffers);
}

static void test_dial_ignores_codes_while_turning() {
  ReceiverController rc(settingsWithId(1), kMac);
  std::uint32_t t = holdDial(rc, 0, 0, 400);
  // Turning from 0 to 7 passes other codes for a few ms each.
  for (std::uint8_t code : {1, 3, 2, 6}) t = holdDial(rc, code, t, 40);
  TEST_ASSERT_EQUAL(1, rc.settings().id);
  holdDial(rc, 7, t, 400);
  TEST_ASSERT_EQUAL(8, rc.settings().id);
}

static void test_dial_position_16_and_invalid_codes() {
  ReceiverController rc(settingsWithId(1), kMac);
  holdDial(rc, 15, 0, 400);
  TEST_ASSERT_EQUAL(16, rc.settings().id);
  holdDial(rc, 16, 500, 400);  // not a switch position
  TEST_ASSERT_EQUAL(16, rc.settings().id);
}

static void test_dial_keeps_bridge_number_until_turned() {
  ReceiverController rc(settingsWithId(1), kMac);
  std::uint32_t t = holdDial(rc, 2, 0, 400);
  TEST_ASSERT_EQUAL(3, rc.settings().id);
  rc.takeSettingsChanged();

  // Bridge renumbers this receiver to 12 (spare swapped in during a show).
  std::uint8_t buf[kMaxFrameSize];
  std::size_t n = commandFrame(buf, kMac, CommandType::SetReceiverId, 12);
  rc.onRadioFrame(buf, n, -60, t);
  t = holdDial(rc, 2, t, 1000);
  TEST_ASSERT_EQUAL(12, rc.settings().id);
  TEST_ASSERT_TRUE(rc.display(t).dialDiffers);
  TEST_ASSERT_EQUAL(3, rc.display(t).dialNumber);

  // Power cycle with the switch untouched: number stays 12.
  rc.takeSettingsChanged();
  ReceiverController again(rc.settings(), kMac);
  t = holdDial(again, 2, 0, 1000);
  TEST_ASSERT_EQUAL(12, again.settings().id);
  TEST_ASSERT_FALSE(again.takeSettingsChanged());

  // Turning the switch takes over again.
  holdDial(again, 5, t, 400);
  TEST_ASSERT_EQUAL(6, again.settings().id);
}

static void test_dial_turned_while_off_applies_at_start() {
  ReceiverSettings s = settingsWithId(3);
  s.dialPosition = 2;
  ReceiverController rc(s, kMac);
  holdDial(rc, 9, 0, 400);
  TEST_ASSERT_EQUAL(10, rc.settings().id);
}

static void test_dial_off_is_ignored() {
  ReceiverSettings s = settingsWithId(7);
  s.dialEnabled = false;
  ReceiverController rc(s, kMac);
  std::uint32_t t = holdDial(rc, 0, 0, 1000);
  TEST_ASSERT_EQUAL(7, rc.settings().id);
  TEST_ASSERT_FALSE(rc.display(t).dialDiffers);
  TEST_ASSERT_EQUAL(ReceiverSettings::kNoDialPosition, rc.dialPosition());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_battery_curve);
  RUN_TEST(test_shows_own_slot_only);
  RUN_TEST(test_ignores_other_network_and_garbage);
  RUN_TEST(test_link_lost_after_two_seconds);
  RUN_TEST(test_source_lost_shows_amber);
  RUN_TEST(test_commands_for_own_mac_only);
  RUN_TEST(test_identify_blinks_for_given_seconds);
  RUN_TEST(test_short_press_cycles_brightness);
  RUN_TEST(test_long_press_selects_id);
  RUN_TEST(test_select_id_times_out_without_saving);
  RUN_TEST(test_status_frames);
  RUN_TEST(test_dial_sets_number_after_settling);
  RUN_TEST(test_dial_ignores_codes_while_turning);
  RUN_TEST(test_dial_position_16_and_invalid_codes);
  RUN_TEST(test_dial_keeps_bridge_number_until_turned);
  RUN_TEST(test_dial_turned_while_off_applies_at_start);
  RUN_TEST(test_dial_off_is_ignored);
  RUN_TEST(test_registry);
  RUN_TEST(test_status_echoes_stamp_and_reports_wifi);
  RUN_TEST(test_espnow_status_has_no_wifi_flag_and_no_echo_without_stamp);
  RUN_TEST(test_full_radio_only_when_it_matters);
  RUN_TEST(test_channel_scanner_stays_while_frames_arrive);
  RUN_TEST(test_channel_scanner_hops_and_locks);
  return UNITY_END();
}
