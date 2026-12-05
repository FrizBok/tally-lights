#include <unity.h>

#include "tally_mapping.h"

using namespace tally;

void setUp() {}
void tearDown() {}

#define ASSERT_STATE(expected, actual) \
  TEST_ASSERT_EQUAL_STRING(toString(expected), toString(actual))

static SourceSnapshot atemSnapshot() {
  SourceSnapshot s;
  s.connected = true;
  // Main M/E built-in tally: input 1 program, input 2 preview, input 3 keyed
  // on air (program as well).
  s.inputTally = {TallyState::Off, TallyState::Program, TallyState::Preview, TallyState::Program};
  // M/E 1 mirrors the built-in tally, M/E 2 has its own selection.
  s.mixEffects = {{1, 2}, {5, 6}};
  s.auxSources = {7, 1};
  return s;
}

static void test_disconnected_source_is_always_off() {
  SourceSnapshot s = atemSnapshot();
  s.connected = false;
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forInput(1), s));
}

static void test_unassigned_slot_is_off() {
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::none(), atemSnapshot()));
}

static void test_main_tally_uses_builtin_tally() {
  const SourceSnapshot s = atemSnapshot();
  ASSERT_STATE(TallyState::Program, evaluate(Assignment::forInput(1), s));
  ASSERT_STATE(TallyState::Preview, evaluate(Assignment::forInput(2), s));
  ASSERT_STATE(TallyState::Program, evaluate(Assignment::forInput(3), s));
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forInput(99), s));
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forInput(0), s));
}

static void test_other_mix_effect() {
  const SourceSnapshot s = atemSnapshot();
  const BusSelector me2{BusKind::MixEffect, 1};
  ASSERT_STATE(TallyState::Program, evaluate(Assignment::forInput(5, me2), s));
  ASSERT_STATE(TallyState::Preview, evaluate(Assignment::forInput(6, me2), s));
  // Input 1 is on air on M/E 1 but not on M/E 2.
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forInput(1, me2), s));
  // A M/E the switcher does not have.
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forInput(5, {BusKind::MixEffect, 3}), s));
}

static void test_aux_is_program_only() {
  const SourceSnapshot s = atemSnapshot();
  ASSERT_STATE(TallyState::Program, evaluate(Assignment::forInput(7, {BusKind::Aux, 0}), s));
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forInput(2, {BusKind::Aux, 0}), s));
  ASSERT_STATE(TallyState::Program, evaluate(Assignment::forInput(1, {BusKind::Aux, 1}), s));
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forInput(7, {BusKind::Aux, 9}), s));
}

static void test_obs_scenes() {
  SourceSnapshot s;
  s.connected = true;
  s.programScene = "Cam 1";
  s.previewScene = "Cam 2";
  ASSERT_STATE(TallyState::Program, evaluate(Assignment::forScenes({"Cam 1"}), s));
  ASSERT_STATE(TallyState::Preview, evaluate(Assignment::forScenes({"Cam 2"}), s));
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forScenes({"Cam 3"}), s));
  // Several scenes per receiver, program wins regardless of order.
  ASSERT_STATE(TallyState::Program, evaluate(Assignment::forScenes({"Cam 2", "Cam 1"}), s));
  // Scene names are case sensitive like in OBS.
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forScenes({"cam 1"}), s));
}

static void test_obs_without_studio_mode() {
  SourceSnapshot s;
  s.connected = true;
  s.programScene = "Cam 1";
  // previewScene empty: an empty scene name in the config must not match.
  ASSERT_STATE(TallyState::Off, evaluate(Assignment::forScenes({""}), s));
}

static void test_compute_tally_fills_frame() {
  AssignmentTable table;
  table[0] = Assignment::forInput(1);
  table[1] = Assignment::forInput(2);
  table[15] = Assignment::forInput(5, {BusKind::MixEffect, 1});
  TallyFrame f;
  computeTally(table, atemSnapshot(), f);
  TEST_ASSERT_TRUE(f.sourceConnected());
  ASSERT_STATE(TallyState::Program, f.stateFor(1));
  ASSERT_STATE(TallyState::Preview, f.stateFor(2));
  ASSERT_STATE(TallyState::Off, f.stateFor(3));
  ASSERT_STATE(TallyState::Program, f.stateFor(16));

  SourceSnapshot lost = atemSnapshot();
  lost.connected = false;
  computeTally(table, lost, f);
  TEST_ASSERT_FALSE(f.sourceConnected());
  ASSERT_STATE(TallyState::Off, f.stateFor(1));
}

static void test_combine() {
  ASSERT_STATE(TallyState::Program, combine(TallyState::Preview, TallyState::Program));
  ASSERT_STATE(TallyState::Preview, combine(TallyState::Preview, TallyState::Off));
  ASSERT_STATE(TallyState::Off, combine(TallyState::Off, TallyState::Off));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_disconnected_source_is_always_off);
  RUN_TEST(test_unassigned_slot_is_off);
  RUN_TEST(test_main_tally_uses_builtin_tally);
  RUN_TEST(test_other_mix_effect);
  RUN_TEST(test_aux_is_program_only);
  RUN_TEST(test_obs_scenes);
  RUN_TEST(test_obs_without_studio_mode);
  RUN_TEST(test_compute_tally_fills_frame);
  RUN_TEST(test_combine);
  return UNITY_END();
}
