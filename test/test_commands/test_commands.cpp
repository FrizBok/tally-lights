#include <unity.h>

#include "receiver_commands.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static const MacAddress kA = {0x24, 0x6F, 0x28, 0xAA, 0x00, 0x01};
static const MacAddress kB = {0x24, 0x6F, 0x28, 0xAA, 0x00, 0x02};
static const MacAddress kNew = {0x24, 0x6F, 0x28, 0xAA, 0x00, 0x03};

static void report(ReceiverRegistry& reg, const MacAddress& mac, ReceiverId id, std::uint32_t now) {
  StatusFrame s;
  s.receiverId = id;
  reg.onStatus(mac, s, -50, now);
}

static void test_parse_mac() {
  MacAddress m;
  TEST_ASSERT_TRUE(parseMac("24:6f:28:AA:00:03", m));
  TEST_ASSERT_TRUE(m == kNew);
  TEST_ASSERT_TRUE(parseMac("24-6F-28-AA-00-03", m));
  TEST_ASSERT_FALSE(parseMac("24:6F:28:AA:00", m));
  TEST_ASSERT_FALSE(parseMac("24:6F:28:AA:00:0G", m));
  TEST_ASSERT_FALSE(parseMac("24:6F:28:AA:00:033", m));
}

static void test_not_a_receiver_command() {
  ReceiverRegistry reg;
  TEST_ASSERT_FALSE(planReceiverCommand("assign 1 input 2", reg, 0).recognized);
  TEST_ASSERT_FALSE(planReceiverCommand("", reg, 0).recognized);
}

static void test_identify_by_slot_and_mac() {
  ReceiverRegistry reg;
  report(reg, kA, 5, 1000);
  CommandPlan p = planReceiverCommand("identify 5", reg, 1500);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(1, p.commands.size());
  TEST_ASSERT_TRUE(p.commands[0].mac == kA);
  TEST_ASSERT_TRUE(p.commands[0].type == CommandType::Identify);

  p = planReceiverCommand("identify 24:6F:28:AA:00:01", reg, 1500);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(1, p.commands.size());

  p = planReceiverCommand("identify 7", reg, 1500);
  TEST_ASSERT_FALSE(p.error.empty());
  p = planReceiverCommand("identify 24:6F:28:AA:00:09", reg, 1500);
  TEST_ASSERT_FALSE(p.error.empty());
}

static void test_renumber_unnumbered_device_by_mac() {
  ReceiverRegistry reg;
  report(reg, kNew, kUnassignedReceiver, 1000);
  CommandPlan p = planReceiverCommand("renumber 24:6F:28:AA:00:03 12", reg, 1500);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(1, p.commands.size());
  TEST_ASSERT_TRUE(p.commands[0].type == CommandType::SetReceiverId);
  TEST_ASSERT_EQUAL(12, p.commands[0].argument);

  p = planReceiverCommand("renumber 24:6F:28:AA:00:03 0", reg, 1500);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(0, p.commands[0].argument);

  TEST_ASSERT_FALSE(planReceiverCommand("renumber 24:6F:28:AA:00:03 41", reg, 1500).error.empty());
  TEST_ASSERT_FALSE(planReceiverCommand("renumber 24:6F:28:AA:00:03", reg, 1500).error.empty());
}

static void test_renumber_by_slot_reaches_all_duplicates() {
  ReceiverRegistry reg;
  report(reg, kA, 3, 1000);
  report(reg, kB, 3, 1000);
  CommandPlan p = planReceiverCommand("renumber 3 4", reg, 1500);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(2, p.commands.size());
}

static void test_brightness_range() {
  ReceiverRegistry reg;
  report(reg, kA, 1, 1000);
  CommandPlan p = planReceiverCommand("brightness 1 200", reg, 1500);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(200, p.commands[0].argument);
  TEST_ASSERT_FALSE(planReceiverCommand("brightness 1 256", reg, 1500).error.empty());
}

static void test_replace_clears_old_online_holder() {
  ReceiverRegistry reg;
  report(reg, kA, 4, 1000);
  report(reg, kNew, kUnassignedReceiver, 1000);
  CommandPlan p = planReceiverCommand("replace 4 24:6F:28:AA:00:03", reg, 1500);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(2, p.commands.size());
  TEST_ASSERT_TRUE(p.commands[0].mac == kA);
  TEST_ASSERT_EQUAL(kUnassignedReceiver, p.commands[0].argument);
  TEST_ASSERT_TRUE(p.commands[1].mac == kNew);
  TEST_ASSERT_EQUAL(4, p.commands[1].argument);
}

static void test_replace_offline_holder_untouched() {
  ReceiverRegistry reg;
  report(reg, kA, 4, 1000);  // old unit, battery died
  report(reg, kNew, kUnassignedReceiver, 20000);
  CommandPlan p = planReceiverCommand("replace 4 24:6F:28:AA:00:03", reg, 20000);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(1, p.commands.size());
  TEST_ASSERT_TRUE(p.commands[0].mac == kNew);
  TEST_ASSERT_FALSE(planReceiverCommand("replace 0 24:6F:28:AA:00:03", reg, 20000).error.empty());
  TEST_ASSERT_FALSE(planReceiverCommand("replace 4 24:6F:28:AA:00:09", reg, 20000).error.empty());
}

static void test_unpair_and_registry_remove() {
  ReceiverRegistry reg;
  report(reg, kA, 5, 1000);
  report(reg, kB, 6, 1000);
  CommandPlan p = planReceiverCommand("unpair 5", reg, 1500);
  TEST_ASSERT_TRUE(p.error.empty());
  TEST_ASSERT_EQUAL(1, p.commands.size());
  TEST_ASSERT_TRUE(p.commands[0].type == CommandType::Unpair);
  TEST_ASSERT_TRUE(p.commands[0].mac == kA);
  TEST_ASSERT_FALSE(planReceiverCommand("unpair", reg, 1500).error.empty());
  reg.remove(kA);
  TEST_ASSERT_EQUAL(1, reg.all().size());
  TEST_ASSERT_TRUE(reg.find(kA) == nullptr);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_parse_mac);
  RUN_TEST(test_not_a_receiver_command);
  RUN_TEST(test_identify_by_slot_and_mac);
  RUN_TEST(test_renumber_unnumbered_device_by_mac);
  RUN_TEST(test_renumber_by_slot_reaches_all_duplicates);
  RUN_TEST(test_brightness_range);
  RUN_TEST(test_replace_clears_old_online_holder);
  RUN_TEST(test_replace_offline_holder_untouched);
  RUN_TEST(test_unpair_and_registry_remove);
  return UNITY_END();
}
