// Persists the bridge configuration in flash (NVS) as its text form.
#pragma once

#include <tally_core.h>

namespace settings {

tally::BridgeConfig load();
bool save(const tally::BridgeConfig& config);
void erase();

}  // namespace settings
