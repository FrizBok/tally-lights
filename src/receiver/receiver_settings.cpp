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
    s.settings.networkId = p.getUShort("network", 1);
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
  p.putUChar("channel", s.channel);
  p.end();
}

}  // namespace receiver_settings
