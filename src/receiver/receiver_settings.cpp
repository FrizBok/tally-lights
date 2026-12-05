#include "receiver_settings.h"

#include <Preferences.h>

namespace receiver_settings {

Stored load() {
  Stored s;
  Preferences p;
  if (p.begin("tally", true)) {
    s.settings.id = p.getUChar("id", tally::kUnassignedReceiver);
    s.settings.brightness = p.getUChar("bright", s.settings.brightness);
    s.settings.frontShowsPreview = p.getBool("frontpvw", false);
    // Not paired until a station was chosen (network 0, no key).
    s.settings.networkId = p.getUShort("network", tally::kPairingNetwork);
    if (p.getBytesLength("key") == s.settings.key.size()) {
      p.getBytes("key", s.settings.key.data(), s.settings.key.size());
    }
    s.settings.powerMode = static_cast<tally::PowerMode>(p.getUChar("power", 0));
    s.settings.packMinutes = p.getUShort("packmin", s.settings.packMinutes);
    s.settings.dialEnabled = p.getBool("dial", true);
    s.settings.dialPosition = p.getUChar("dialpos", tally::ReceiverSettings::kNoDialPosition);
    s.channel = p.getUChar("channel", 1);
    p.end();
  }
  return s;
}

void save(const Stored& s) {
  Preferences p;
  if (!p.begin("tally", false)) return;
  p.putUChar("id", s.settings.id);
  p.putUChar("bright", s.settings.brightness);
  p.putBool("frontpvw", s.settings.frontShowsPreview);
  p.putUShort("network", s.settings.networkId);
  p.putBytes("key", s.settings.key.data(), s.settings.key.size());
  p.putUChar("power", static_cast<std::uint8_t>(s.settings.powerMode));
  p.putUShort("packmin", s.settings.packMinutes);
  p.putBool("dial", s.settings.dialEnabled);
  p.putUChar("dialpos", s.settings.dialPosition);
  p.putUChar("channel", s.channel);
  p.end();
}

}  // namespace receiver_settings
