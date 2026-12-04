// Turns the state reported by a video source (ATEM, vMix, OBS) into a tally
// state per receiver slot. The source adapters fill a SourceSnapshot; the
// bridge configuration holds one Assignment per receiver.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "radio_protocol.h"
#include "tally_types.h"

namespace tally {

enum class BusKind : std::uint8_t {
  // The source's own tally output. For ATEM this follows the main M/E and
  // already includes keyers, DSKs and transitions. For vMix it is the only bus.
  MainTally = 0,
  // A specific ATEM M/E (index 0 = M/E 1): program/preview source of that M/E.
  MixEffect = 1,
  // A specific ATEM aux output (index 0 = Aux 1): program only, no preview.
  Aux = 2,
};

struct BusSelector {
  BusKind kind = BusKind::MainTally;
  std::uint8_t index = 0;
};

struct MixEffectState {
  std::uint16_t program = 0;  // source id, 0 = none
  std::uint16_t preview = 0;
};

// Everything a source adapter knows about the current switcher state.
struct SourceSnapshot {
  bool connected = false;
  // Built-in tally by input number. Index 0 is unused, so inputTally[n] is
  // the state of input n. Inputs beyond the vector size are off.
  std::vector<TallyState> inputTally;
  // ATEM only: program/preview per M/E and the source routed to each aux.
  std::vector<MixEffectState> mixEffects;
  std::vector<std::uint16_t> auxSources;
  // OBS only: current scenes. previewScene is empty outside studio mode.
  std::string programScene;
  std::string previewScene;

  TallyState builtInTally(std::uint16_t input) const {
    return input < inputTally.size() ? inputTally[input] : TallyState::Off;
  }
};

// What a receiver slot shows.
struct Assignment {
  enum class Kind : std::uint8_t {
    None = 0,       // slot unused, always off
    Input = 1,      // ATEM or vMix input number on a bus
    ObsScenes = 2,  // one or more OBS scenes
  };

  Kind kind = Kind::None;
  std::uint16_t input = 0;
  BusSelector bus;
  std::vector<std::string> scenes;

  static Assignment none() { return Assignment{}; }
  static Assignment forInput(std::uint16_t input, BusSelector bus = {}) {
    Assignment a;
    a.kind = Kind::Input;
    a.input = input;
    a.bus = bus;
    return a;
  }
  static Assignment forScenes(std::vector<std::string> scenes) {
    Assignment a;
    a.kind = Kind::ObsScenes;
    a.scenes = std::move(scenes);
    return a;
  }
};

using AssignmentTable = std::array<Assignment, kMaxReceivers>;

// Tally of one receiver slot. Returns Off when the source is disconnected.
TallyState evaluate(const Assignment& assignment, const SourceSnapshot& snapshot);

// Fills states and the source-connected flag of `frame` for all slots.
// Header fields are left untouched.
void computeTally(const AssignmentTable& assignments, const SourceSnapshot& snapshot,
                  TallyFrame& frame);

}  // namespace tally
