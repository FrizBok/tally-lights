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
    s.settings.link = p.getUChar("link", 0) == 1 ? tally::LinkMode::Wifi : tally::LinkMode::EspNow;
    s.wifi.ssid = p.getString("ssid", "").c_str();
    s.wifi.password = p.getString("wpass", "").c_str();
    s.wifi.ip = p.getULong("wip", 0);
    s.wifi.mask = p.getULong("wmask", 0);
    s.wifi.gateway = p.getULong("wgw", 0);
    s.wifi.hubIp = p.getULong("hubip", 0);
    s.wifi.hubPort = p.getUShort("hubport", tally::kHubPort);
    s.wifi.power = static_cast<tally::WifiPower>(p.getUChar("wpower", 0));
    // Wi-Fi mode without a network would never get a tally.
    if (!s.wifi.configured()) s.settings.link = tally::LinkMode::EspNow;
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
  p.putUChar("link", static_cast<std::uint8_t>(s.settings.link));
  p.putString("ssid", s.wifi.ssid.c_str());
  p.putString("wpass", s.wifi.password.c_str());
  p.putULong("wip", s.wifi.ip);
  p.putULong("wmask", s.wifi.mask);
  p.putULong("wgw", s.wifi.gateway);
  p.putULong("hubip", s.wifi.hubIp);
  p.putUShort("hubport", s.wifi.hubPort);
  p.putUChar("wpower", static_cast<std::uint8_t>(s.wifi.power));
  p.end();
}

}  // namespace receiver_settings
