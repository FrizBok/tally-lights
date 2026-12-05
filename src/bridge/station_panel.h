// Colour display, rotary encoder, pair button and on/off key of the
// station. Reads the inputs, hands them to tally::StationUi and draws its
// screens. The display is write-only (SPI), so a missing panel just stays
// dark; the station works without it.
#pragma once

#include <tally_core.h>

namespace station_panel {

void begin();
// Call every loop with the current snapshot; returns actions to carry out.
std::vector<tally::StationAction> poll(const tally::StationView& view, std::uint32_t nowMs);

// Standby from the on/off key (or the console): display dark, ring dim red.
// The firmware stops sending tally frames while it is on.
bool standby();
void setStandby(bool on);

}  // namespace station_panel
