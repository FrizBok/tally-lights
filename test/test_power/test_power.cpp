#include <unity.h>

#include "pack_power.h"
#include "receiver_controller.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static const MacAddress kMac = {0x24, 0x6F, 0x28, 0x01, 0x02, 0x03};

static ReceiverSettings packSettings() {
  ReceiverSettings s;
  s.id = 2;
  s.networkId = 7;
  s.brightness = 96;
  s.powerMode = PowerMode::UsbPack;
  s.packMinutes = 300;
  return s;
}

static std::size_t programFrame(std::uint8_t* buf, std::uint16_t seq) {
  TallyFrame f;
  f.header.networkId = 7;
  f.header.sequence = seq;
  f.flags = TallyFrame::kFlagSourceConnected;
  f.setState(2, TallyState::Program);
  return encode(f, buf, kMaxFrameSize);
}

static void test_pack_age_and_percent() {
  PackPowerMonitor m;
  TEST_ASSERT_EQUAL(255, m.packPercent(0, 300));
  m.update(5000, 4800, 1000);
  TEST_ASSERT_FALSE(m.onBuffer());
  TEST_ASSERT_EQUAL(100, m.packPercent(1000, 300));
  const std::uint32_t twoHours = 2u * 3600u * 1000u;
  m.update(5000, 4800, 1000 + twoHours);
  TEST_ASSERT_EQUAL(twoHours, m.packAgeMs(1000 + twoHours));
  TEST_ASSERT_EQUAL(60, m.packPercent(1000 + twoHours, 300));
  TEST_ASSERT_EQUAL(0, m.packPercent(1000 + 6u * 3600u * 1000u, 300));
}

static void test_swap_resets_pack_age() {
  PackPowerMonitor m;
  m.update(5000, 4800, 0);
  m.update(5000, 4800, 3600000);
  m.update(200, 4700, 3601000);  // pulled
  TEST_ASSERT_TRUE(m.onBuffer());
  TEST_ASSERT_EQUAL(0, m.packPercent(3601000, 300));
  TEST_ASSERT_FALSE(m.flashWritesAllowed());
  m.update(5050, 4500, 3608000);  // new pack
  TEST_ASSERT_FALSE(m.onBuffer());
  TEST_ASSERT_EQUAL(0, m.packAgeMs(3608000));
  TEST_ASSERT_EQUAL(100, m.packPercent(3608000, 300));
  TEST_ASSERT_TRUE(m.flashWritesAllowed());
}

static void test_buffer_time_estimate() {
  PackPowerMonitor m;
  m.update(0, 4800, 0);
  // 0.5 * 5 F * (4.8^2 - 3.8^2) = 21.5 J at 0.6 W = 35.8 s
  TEST_ASSERT_UINT_WITHIN(1, 35, m.secondsUntilLedsOff());
  // plus 0.5 * 5 * (3.8^2 - 2.0^2) = 26.1 J at 0.4 W = 65.3 s
  TEST_ASSERT_UINT_WITHIN(2, 101, m.secondsUntilSleep());
  m.update(0, 3500, 1000);
  TEST_ASSERT_EQUAL(0, m.secondsUntilLedsOff());
  TEST_ASSERT_UINT_WITHIN(2, 51, m.secondsUntilSleep());  // 20.6 J at 0.4 W
  m.update(5000, 4800, 2000);
  TEST_ASSERT_EQUAL(0, m.secondsUntilSleep());
}

static void test_brightness_limits() {
  PackPowerMonitor m;
  m.update(5000, 4800, 0);
  TEST_ASSERT_EQUAL(96, m.frontBrightness(96));
  m.update(0, 4600, 1000);
  TEST_ASSERT_EQUAL(32, m.frontBrightness(96));
  TEST_ASSERT_EQUAL(1, m.frontBrightness(2));
  m.update(0, 3700, 2000);
  TEST_ASSERT_FALSE(m.ledsAllowed());
  TEST_ASSERT_EQUAL(0, m.frontBrightness(96));
  TEST_ASSERT_FALSE(m.shouldSleep());
  m.update(0, 1900, 3000);
  TEST_ASSERT_TRUE(m.shouldSleep());
}

static void test_controller_on_buffer() {
  ReceiverController rc(packSettings(), kMac);
  std::uint8_t buf[kMaxFrameSize];
  rc.setPackPower(5000, 4800, 0);
  std::size_t n = programFrame(buf, 1);
  rc.onRadioFrame(buf, n, -50, 10);
  TEST_ASSERT_TRUE(rc.leds(20).front == color::kRed);
  TEST_ASSERT_EQUAL(96, rc.frontBrightness());

  rc.setPackPower(100, 4700, 1000);
  n = programFrame(buf, 2);
  rc.onRadioFrame(buf, n, -50, 1010);
  TEST_ASSERT_TRUE(rc.leds(1020).front == color::kRed);  // tally stays visible
  TEST_ASSERT_EQUAL(32, rc.frontBrightness());
  DisplayModel d = rc.display(1020);
  TEST_ASSERT_TRUE(d.onBuffer);
  TEST_ASSERT_FALSE(d.ledsOff);
  TEST_ASSERT_TRUE(d.bufferSeconds > 20);

  rc.setPackPower(100, 3600, 30000);
  n = programFrame(buf, 3);
  rc.onRadioFrame(buf, n, -50, 30010);
  TEST_ASSERT_TRUE(rc.leds(30020).front == color::kOff);
  TEST_ASSERT_TRUE(rc.leds(30020).back == color::kOff);
  TEST_ASSERT_TRUE(rc.display(30020).ledsOff);
}

static void test_settings_held_while_on_buffer() {
  ReceiverController rc(packSettings(), kMac);
  rc.setPackPower(100, 4700, 0);
  rc.onButton(true, 100);
  rc.onButton(false, 200);  // short press: brightness change
  TEST_ASSERT_FALSE(rc.takeSettingsChanged());
  rc.setPackPower(5000, 4500, 5000);
  TEST_ASSERT_TRUE(rc.takeSettingsChanged());
  TEST_ASSERT_FALSE(rc.takeSettingsChanged());
}

static void test_status_flags() {
  ReceiverController rc(packSettings(), kMac);
  std::uint8_t buf[kMaxFrameSize];
  rc.setPackPower(5000, 4800, 0);
  std::size_t n = 0;
  std::uint32_t t = 0;
  while ((n = rc.pollStatus(t, buf, sizeof buf)) == 0) t += 10;
  StatusFrame s;
  TEST_ASSERT_TRUE(decode(buf, n, 7, s) == DecodeResult::Ok);
  TEST_ASSERT_EQUAL(StatusFrame::kFlagUsbPack | StatusFrame::kFlagUsbPower, s.flags & ~StatusFrame::kFlagLinkLost);
  TEST_ASSERT_EQUAL(100, s.batteryPercent);
  TEST_ASSERT_EQUAL(4800, s.batteryMillivolts);

  rc.setPackPower(0, 4600, t + 100);
  while ((n = rc.pollStatus(t, buf, sizeof buf)) == 0) t += 10;
  TEST_ASSERT_TRUE(decode(buf, n, 7, s) == DecodeResult::Ok);
  TEST_ASSERT_EQUAL(StatusFrame::kFlagUsbPack | StatusFrame::kFlagOnBuffer, s.flags & ~StatusFrame::kFlagLinkLost);
  TEST_ASSERT_EQUAL(0, s.batteryPercent);
}

static void test_battery_mode_unchanged() {
  ReceiverSettings s = packSettings();
  s.powerMode = PowerMode::Battery;
  ReceiverController rc(s, kMac);
  rc.setBattery(3900, false);
  TEST_ASSERT_EQUAL(96, rc.frontBrightness());
  TEST_ASSERT_FALSE(rc.shouldSleep());
  TEST_ASSERT_FALSE(rc.display(0).onBuffer);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_pack_age_and_percent);
  RUN_TEST(test_swap_resets_pack_age);
  RUN_TEST(test_buffer_time_estimate);
  RUN_TEST(test_brightness_limits);
  RUN_TEST(test_controller_on_buffer);
  RUN_TEST(test_settings_held_while_on_buffer);
  RUN_TEST(test_status_flags);
  RUN_TEST(test_battery_mode_unchanged);
  return UNITY_END();
}
