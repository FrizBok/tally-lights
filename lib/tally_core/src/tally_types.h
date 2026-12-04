// Core tally types shared by bridge and receiver.
#pragma once

#include <cstddef>
#include <cstdint>

namespace tally {

// Maximum number of receiver slots the system is designed for.
constexpr std::size_t kMaxReceivers = 40;

// Receiver ids are 1-based (1..kMaxReceivers). 0 means "unassigned".
using ReceiverId = std::uint8_t;
constexpr ReceiverId kUnassignedReceiver = 0;

inline constexpr bool isValidReceiverId(ReceiverId id) {
  return id >= 1 && id <= kMaxReceivers;
}

// Only program and preview are supported (see concept). Values are encoded
// on the radio as 2 bits, value 3 is reserved.
enum class TallyState : std::uint8_t {
  Off = 0,
  Preview = 1,
  Program = 2,
};

inline constexpr const char* toString(TallyState s) {
  switch (s) {
    case TallyState::Off: return "off";
    case TallyState::Preview: return "preview";
    case TallyState::Program: return "program";
  }
  return "?";
}

// Combines two states: program wins over preview wins over off.
inline constexpr TallyState combine(TallyState a, TallyState b) {
  return static_cast<std::uint8_t>(a) >= static_cast<std::uint8_t>(b) ? a : b;
}

}  // namespace tally
