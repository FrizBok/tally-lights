// Core tally types shared by bridge and receiver.
#pragma once

#include <cstddef>
#include <cstdint>

namespace tally {

// Receiver slots per station. More cameras: add a station with the next
// bank (bank 1 = cameras 1-16, bank 2 = 17-32, bank 3 = 33-48).
constexpr std::size_t kMaxReceivers = 16;
constexpr std::uint8_t kMaxBanks = 3;

// Camera number shown for a slot of a station in `bank`.
inline constexpr unsigned cameraNumber(std::uint8_t bank, unsigned slot) {
  return (bank >= 1 && bank <= kMaxBanks ? (bank - 1u) * kMaxReceivers : 0u) + slot;
}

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
