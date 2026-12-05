#include <unity.h>

#include "bridge_config.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static void test_defaults_follow_inputs() {
  const BridgeConfig c = BridgeConfig::defaults();
  TEST_ASSERT_EQUAL(static_cast<int>(SourceType::None), static_cast<int>(c.source.type));
  TEST_ASSERT_EQUAL_STRING("input 1", describeAssignment(c.assignments[0]).c_str());
  TEST_ASSERT_EQUAL_STRING("input 16", describeAssignment(c.assignments[15]).c_str());
}

static void test_source_commands() {
  BridgeConfig c;
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "source atem 192.168.10.240").c_str());
  TEST_ASSERT_EQUAL(static_cast<int>(SourceType::Atem), static_cast<int>(c.source.type));
  TEST_ASSERT_EQUAL(9910, c.source.effectivePort());
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "  source obs obs.local 4456  ").c_str());
  TEST_ASSERT_EQUAL(4456, c.source.effectivePort());
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "password my secret pw").c_str());
  TEST_ASSERT_EQUAL_STRING("my secret pw", c.source.password.c_str());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "source tricaster 1.2.3.4").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "source vmix 1.2.3.4 99999").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "source vmix").size());
}

static void test_assign_commands() {
  BridgeConfig c;
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "assign 3 input 5 me 2").c_str());
  TEST_ASSERT_EQUAL(static_cast<int>(BusKind::MixEffect), static_cast<int>(c.assignments[2].bus.kind));
  TEST_ASSERT_EQUAL(1, c.assignments[2].bus.index);
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "assign 4 input 7 aux 1").c_str());
  TEST_ASSERT_EQUAL_STRING("input 7 aux 1", describeAssignment(c.assignments[3]).c_str());
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "assign 5 scene Cam 5 | Cam 5 close").c_str());
  TEST_ASSERT_EQUAL(2, c.assignments[4].scenes.size());
  TEST_ASSERT_EQUAL_STRING("Cam 5 close", c.assignments[4].scenes[1].c_str());

  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "assign 41 input 1").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "assign 0 input 1").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "assign 1 input x").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "assign 1 input 2 me 9").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "assign 1 input 2 me").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "assign 1 scene").size());
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "unassign 3").c_str());
  TEST_ASSERT_EQUAL_STRING("none", describeAssignment(c.assignments[2]).c_str());
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "# comment").c_str());
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "").c_str());
}

static void test_radio_commands() {
  BridgeConfig c;
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "network 4711").c_str());
  TEST_ASSERT_EQUAL(4711, c.networkId);
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "channel 11").c_str());
  TEST_ASSERT_EQUAL(11, c.channel);
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "channel 14").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "network 0").size());
}

static void test_serialize_roundtrip() {
  BridgeConfig c = BridgeConfig::defaults();
  applyConfigText(c,
                  "source obs 10.0.0.2 4456\npassword a b\nnetwork 9\nchannel 6\n"
                  "assign 2 scene Cam 2|Wide\nassign 3 input 5 me 2\nunassign 16\n");
  const std::string text = serializeConfig(c);
  BridgeConfig d;
  TEST_ASSERT_EQUAL(0, applyConfigText(d, text));
  TEST_ASSERT_EQUAL_STRING(text.c_str(), serializeConfig(d).c_str());
  TEST_ASSERT_EQUAL_STRING("a b", d.source.password.c_str());
  TEST_ASSERT_EQUAL_STRING("scene Cam 2|Wide", describeAssignment(d.assignments[1]).c_str());
}

static void test_bank_command_and_shift() {
  BridgeConfig c = BridgeConfig::defaults();
  TEST_ASSERT_EQUAL(0, c.bank);
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "bank 2").c_str());
  TEST_ASSERT_EQUAL(2, c.bank);
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "bank 4").size());
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "bank auto").c_str());
  TEST_ASSERT_EQUAL(0, c.bank);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, serializeConfig(c).find("bank auto\n"));
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "bank auto 2").c_str());
  TEST_ASSERT_EQUAL(0, c.bank);
  TEST_ASSERT_EQUAL(2, c.autoBank);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, serializeConfig(c).find("bank auto 2\n"));

  applyConfigText(c, "assign 2 input 9\nassign 3 input 3 me 2\nassign 4 scene Cam\n");
  shiftDefaultAssignments(c, 1, 2);
  TEST_ASSERT_EQUAL_STRING("input 17", describeAssignment(c.assignments[0]).c_str());
  TEST_ASSERT_EQUAL_STRING("input 9", describeAssignment(c.assignments[1]).c_str());
  TEST_ASSERT_EQUAL_STRING("input 3 me 2", describeAssignment(c.assignments[2]).c_str());
  TEST_ASSERT_EQUAL_STRING("scene Cam", describeAssignment(c.assignments[3]).c_str());
  TEST_ASSERT_EQUAL_STRING("input 32", describeAssignment(c.assignments[15]).c_str());
  shiftDefaultAssignments(c, 2, 1);
  TEST_ASSERT_EQUAL_STRING("input 1", describeAssignment(c.assignments[0]).c_str());
}

static void test_apply_text_counts_errors() {
  BridgeConfig c;
  TEST_ASSERT_EQUAL(2, applyConfigText(c, "network 2\nbogus\nchannel 99\n"));
  TEST_ASSERT_EQUAL(2, c.networkId);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_defaults_follow_inputs);
  RUN_TEST(test_source_commands);
  RUN_TEST(test_assign_commands);
  RUN_TEST(test_radio_commands);
  RUN_TEST(test_serialize_roundtrip);
  RUN_TEST(test_bank_command_and_shift);
  RUN_TEST(test_apply_text_counts_errors);
  return UNITY_END();
}
