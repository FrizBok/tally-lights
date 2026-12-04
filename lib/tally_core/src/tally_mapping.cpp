#include "tally_mapping.h"

namespace tally {
namespace {

TallyState evaluateInput(const Assignment& a, const SourceSnapshot& s) {
  if (a.input == 0) return TallyState::Off;
  switch (a.bus.kind) {
    case BusKind::MainTally:
      return s.builtInTally(a.input);
    case BusKind::MixEffect: {
      if (a.bus.index >= s.mixEffects.size()) return TallyState::Off;
      const MixEffectState& me = s.mixEffects[a.bus.index];
      if (me.program == a.input) return TallyState::Program;
      if (me.preview == a.input) return TallyState::Preview;
      return TallyState::Off;
    }
    case BusKind::Aux: {
      if (a.bus.index >= s.auxSources.size()) return TallyState::Off;
      return s.auxSources[a.bus.index] == a.input ? TallyState::Program : TallyState::Off;
    }
  }
  return TallyState::Off;
}

TallyState evaluateScenes(const Assignment& a, const SourceSnapshot& s) {
  TallyState result = TallyState::Off;
  for (const std::string& scene : a.scenes) {
    if (scene.empty()) continue;
    if (scene == s.programScene) return TallyState::Program;
    if (scene == s.previewScene) result = TallyState::Preview;
  }
  return result;
}

}  // namespace

TallyState evaluate(const Assignment& assignment, const SourceSnapshot& snapshot) {
  if (!snapshot.connected) return TallyState::Off;
  switch (assignment.kind) {
    case Assignment::Kind::None: return TallyState::Off;
    case Assignment::Kind::Input: return evaluateInput(assignment, snapshot);
    case Assignment::Kind::ObsScenes: return evaluateScenes(assignment, snapshot);
  }
  return TallyState::Off;
}

void computeTally(const AssignmentTable& assignments, const SourceSnapshot& snapshot,
                  TallyFrame& frame) {
  for (std::size_t i = 0; i < kMaxReceivers; ++i) {
    frame.states[i] = evaluate(assignments[i], snapshot);
  }
  if (snapshot.connected) {
    frame.flags |= TallyFrame::kFlagSourceConnected;
  } else {
    frame.flags &= static_cast<std::uint8_t>(~TallyFrame::kFlagSourceConnected);
  }
}

}  // namespace tally
