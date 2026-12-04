#include <unity.h>

#include "indicator.h"
#include "link_timing.h"

using namespace tally;

void setUp() {}
void tearDown() {}

// Counts sends while stepping the clock 1 ms at a time.
static int countSends(TxScheduler& s, std::uint32_t from, std::uint32_t to) {
  int n = 0;
  for (std::uint32_t t = from; t != to; ++t) n += s.poll(t) ? 1 : 0;
  return n;
}

static void test_keepalive_every_100ms() {
  TxScheduler s;
  TEST_ASSERT_TRUE(s.poll(0));  // first frame right after boot
  TEST_ASSERT_FALSE(s.poll(99));
  TEST_ASSERT_TRUE(s.poll(100));
  TEST_ASSERT_EQUAL(10, countSends(s, 101, 1101));
}

static void test_change_sends_burst_of_three() {
  TxScheduler s;
  s.poll(0);
  s.notifyChanged();
  TEST_ASSERT_TRUE(s.poll(37));   // immediately, not waiting for keepalive
  TEST_ASSERT_FALSE(s.poll(38));
  TEST_ASSERT_TRUE(s.poll(42));   // +5 ms
  TEST_ASSERT_TRUE(s.poll(47));   // +5 ms
  TEST_ASSERT_FALSE(s.poll(52));  // burst done
  TEST_ASSERT_TRUE(s.poll(147));  // keepalive restarts after last send
}

static void test_change_during_burst_restarts_burst() {
  TxScheduler s;
  s.poll(0);
  s.notifyChanged();
  TEST_ASSERT_TRUE(s.poll(10));
  s.notifyChanged();
  TEST_ASSERT_TRUE(s.poll(11));
  TEST_ASSERT_EQUAL(2, countSends(s, 12, 30));
}

static void test_scheduler_survives_clock_wrap() {
  TxScheduler s;
  const std::uint32_t start = 0xFFFFFFFFu - 150;
  TEST_ASSERT_TRUE(s.poll(start));
  TEST_ASSERT_EQUAL(3, countSends(s, start + 1, start + 301));
}

static void test_link_alive_and_timeout() {
  LinkMonitor m(2000);
  TEST_ASSERT_FALSE(m.linkAlive(0));
  m.onFrame(1000, 1);
  TEST_ASSERT_TRUE(m.linkAlive(1000));
  TEST_ASSERT_TRUE(m.linkAlive(2999));
  TEST_ASSERT_FALSE(m.linkAlive(3000));
  m.onFrame(3500, 2);
  TEST_ASSERT_TRUE(m.linkAlive(3600));
}

static void test_link_counts_lost_frames() {
  LinkMonitor m;
  m.onFrame(0, 10);
  m.onFrame(1, 11);
  m.onFrame(2, 11);  // duplicate is ignored
  m.onFrame(3, 15);  // 12, 13, 14 lost
  TEST_ASSERT_EQUAL(3, m.lostFrames());
  TEST_ASSERT_EQUAL(3, m.receivedFrames());
  m.onFrame(4, 0);   // 65535 -> 0 wrap after many frames is "reboot", not loss
  m.onFrame(5, 65535);
  m.onFrame(6, 0);   // genuine wrap, no loss
  TEST_ASSERT_EQUAL(3, m.lostFrames());
}

static void test_link_survives_clock_wrap() {
  LinkMonitor m(2000);
  m.onFrame(0xFFFFFF00u, 1);
  TEST_ASSERT_TRUE(m.linkAlive(0x00000100u));
  TEST_ASSERT_FALSE(m.linkAlive(0x00000800u));
}

static IndicatorInput normal(TallyState st) {
  IndicatorInput in;
  in.state = st;
  in.linkAlive = true;
  in.sourceConnected = true;
  return in;
}

static void test_indicator_program_preview_off() {
  IndicatorOutput o = indicatorFor(normal(TallyState::Program));
  TEST_ASSERT_TRUE(o.front == color::kRed);
  TEST_ASSERT_TRUE(o.back == color::kRed);

  o = indicatorFor(normal(TallyState::Preview));
  TEST_ASSERT_TRUE(o.front == color::kOff);
  TEST_ASSERT_TRUE(o.back == color::kGreen);

  IndicatorInput in = normal(TallyState::Preview);
  in.frontShowsPreview = true;
  TEST_ASSERT_TRUE(indicatorFor(in).front == color::kGreen);

  o = indicatorFor(normal(TallyState::Off));
  TEST_ASSERT_TRUE(o.front == color::kOff);
  TEST_ASSERT_TRUE(o.back == color::kOff);
}

static void test_indicator_link_lost_never_shows_red() {
  IndicatorInput in = normal(TallyState::Program);
  in.linkAlive = false;
  bool sawBlue = false;
  for (std::uint32_t t = 0; t < 2000; t += 10) {
    in.nowMs = t;
    IndicatorOutput o = indicatorFor(in);
    TEST_ASSERT_TRUE(o.front == color::kOff);
    TEST_ASSERT_TRUE(o.back == color::kBlue || o.back == color::kOff);
    sawBlue |= o.back == color::kBlue;
  }
  TEST_ASSERT_TRUE(sawBlue);
}

static void test_indicator_source_lost_shows_amber() {
  IndicatorInput in = normal(TallyState::Program);
  in.sourceConnected = false;
  in.nowMs = 100;
  IndicatorOutput o = indicatorFor(in);
  TEST_ASSERT_TRUE(o.front == color::kOff);
  TEST_ASSERT_TRUE(o.back == color::kAmber);
  in.nowMs = 600;
  TEST_ASSERT_TRUE(indicatorFor(in).back == color::kOff);
}

static void test_indicator_identify_overrides_everything() {
  IndicatorInput in = normal(TallyState::Program);
  in.linkAlive = false;
  in.identify = true;
  in.nowMs = 0;
  IndicatorOutput o = indicatorFor(in);
  TEST_ASSERT_TRUE(o.front == color::kWhite);
  TEST_ASSERT_TRUE(o.back == color::kWhite);
  in.nowMs = 200;
  TEST_ASSERT_TRUE(indicatorFor(in).front == color::kOff);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_keepalive_every_100ms);
  RUN_TEST(test_change_sends_burst_of_three);
  RUN_TEST(test_change_during_burst_restarts_burst);
  RUN_TEST(test_scheduler_survives_clock_wrap);
  RUN_TEST(test_link_alive_and_timeout);
  RUN_TEST(test_link_counts_lost_frames);
  RUN_TEST(test_link_survives_clock_wrap);
  RUN_TEST(test_indicator_program_preview_off);
  RUN_TEST(test_indicator_link_lost_never_shows_red);
  RUN_TEST(test_indicator_source_lost_shows_amber);
  RUN_TEST(test_indicator_identify_overrides_everything);
  return UNITY_END();
}
