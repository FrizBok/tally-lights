// OLED, rotary encoder and pair button of the station. Reads the inputs,
// hands them to tally::StationUi and draws its screens. Works without the
// panel too: a missing display is detected and skipped.
#pragma once

#include <tally_core.h>

namespace station_panel {

void begin();
// Call every loop with the current snapshot; returns actions to carry out.
std::vector<tally::StationAction> poll(const tally::StationView& view, std::uint32_t nowMs);
bool displayFound();

}  // namespace station_panel
