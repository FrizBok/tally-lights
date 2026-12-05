// Commands the bridge sends to receivers (identify, renumber, brightness,
// replace), parsed from console or web text and resolved against the
// registry. Kept free of radio I/O so it can be unit tested.
//
//   identify <slot|mac>
//   renumber <slot|mac> <new 0-16>     0 = no number
//   brightness <slot|mac> <0-255>
//   replace <slot> <mac>               device <mac> takes over <slot>; any other
//                                      online device with that number is set to 0
//   unpair <slot|mac>                  receiver forgets this station
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "radio_protocol.h"
#include "receiver_registry.h"

namespace tally {

struct PlannedCommand {
  MacAddress mac{};
  CommandType type = CommandType::Identify;
  std::uint8_t argument = 0;
};

struct CommandPlan {
  bool recognized = false;     // false: not a receiver command at all
  std::string error;           // set when recognized but invalid
  std::vector<PlannedCommand> commands;
};

// Parses "AA:BB:CC:DD:EE:FF" (also with '-', any case).
bool parseMac(const std::string& text, MacAddress& out);

CommandPlan planReceiverCommand(const std::string& line, const ReceiverRegistry& registry,
                                std::uint32_t nowMs);

}  // namespace tally
