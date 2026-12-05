#pragma once

#include <cstdint>

namespace tally {

// Bump the minor version for every release flashed to devices. Sent in the
// status frame so the bridge can show mismatched firmware.
constexpr std::uint8_t kFirmwareMajor = 0;
constexpr std::uint8_t kFirmwareMinor = 10;
constexpr std::uint16_t kFirmwareVersion = (kFirmwareMajor << 8) | kFirmwareMinor;

}  // namespace tally
