#include "settings.h"

#include <Preferences.h>

namespace settings {
namespace {
constexpr const char* kNamespace = "tally";
constexpr const char* kKey = "config";
}  // namespace

tally::BridgeConfig load() {
  tally::BridgeConfig config = tally::BridgeConfig::defaults();
  Preferences prefs;
  if (prefs.begin(kNamespace, true)) {
    const String text = prefs.getString(kKey, "");
    prefs.end();
    if (text.length() > 0) tally::applyConfigText(config, text.c_str());
  }
  return config;
}

bool save(const tally::BridgeConfig& config) {
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  const std::string text = tally::serializeConfig(config);
  const bool ok = prefs.putString(kKey, text.c_str()) == text.size();
  prefs.end();
  return ok;
}

void erase() {
  Preferences prefs;
  if (prefs.begin(kNamespace, false)) {
    prefs.clear();
    prefs.end();
  }
}

}  // namespace settings
