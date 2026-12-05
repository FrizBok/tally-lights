#include "web_api.h"

#include <ArduinoJson.h>

#include <cstdio>

namespace tally {

std::string macToString(const MacAddress& m) {
  char buf[18];
  std::snprintf(buf, sizeof buf, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return buf;
}

std::string statusJson(const BridgeStatus& s, const BridgeConfig& config) {
  JsonDocument doc;
  doc["firmware"] = s.firmware;
  doc["ethernet"] = s.ethernet;
  doc["kind"] = s.hub ? "hub" : "station";
  doc["uptime"] = s.uptimeMs / 1000;
  JsonObject source = doc["source"].to<JsonObject>();
  source["type"] = toString(config.source.type);
  source["connected"] = s.sourceConnected;
  source["status"] = s.sourceStatus;
  JsonObject radio = doc["radio"].to<JsonObject>();
  radio["ok"] = s.radioOk;
  radio["channel"] = config.channel;
  radio["network"] = config.networkId;
  radio["name"] = config.name;
  radio["link"] = s.hub ? "wifi" : "espnow";
  radio["pairing"] = s.pairingSeconds;
  JsonObject bank = doc["bank"].to<JsonObject>();
  bank["bank"] = s.bank;
  bank["auto"] = config.bank == 0;
  bank["first"] = cameraNumber(s.bank, 1);
  bank["conflict"] = s.bankConflict;
  JsonArray group = doc["group"].to<JsonArray>();
  if (s.group) {
    for (const PeerStation& p : *s.group) {
      JsonObject o = group.add<JsonObject>();
      o["ip"] = ipToString(p.ip);
      o["name"] = p.name;
      o["bank"] = p.bank;
      o["channel"] = p.channel;
    }
  }

  JsonArray tally = doc["tally"].to<JsonArray>();
  for (ReceiverId id = 1; id <= kMaxReceivers; ++id) {
    tally.add(toString(s.frame ? s.frame->stateFor(id) : TallyState::Off));
  }

  JsonArray receivers = doc["receivers"].to<JsonArray>();
  if (s.receivers) {
    for (const ReceiverInfo& r : s.receivers->all()) {
      JsonObject o = receivers.add<JsonObject>();
      o["mac"] = macToString(r.mac);
      o["id"] = r.id;
      o["online"] = r.online(s.uptimeMs);
      o["duplicate"] = isValidReceiverId(r.id) && s.receivers->withId(r.id, s.uptimeMs).size() > 1;
      o["batteryMv"] = r.batteryMillivolts;
      if (r.batteryPercent <= 100) o["batteryPercent"] = r.batteryPercent;
      o["usb"] = (r.flags & StatusFrame::kFlagUsbPower) != 0;
      o["power"] = (r.flags & StatusFrame::kFlagUsbPack) ? "pack" : "battery";
      o["onBuffer"] = (r.flags & StatusFrame::kFlagOnBuffer) != 0;
      o["rssiRx"] = r.rssiAtReceiver;
      o["rssiTx"] = r.rssiAtBridge;
      o["linkIssues"] = (r.flags & StatusFrame::kFlagLinkLost) != 0;
      o["brightness"] = r.brightness;
      o["firmware"] = std::to_string(r.firmwareVersion >> 8) + "." + std::to_string(r.firmwareVersion & 0xFF);
      o["seenAgo"] = (s.uptimeMs - r.lastSeenMs) / 1000;
      o["link"] = (r.flags & StatusFrame::kFlagWifi) ? "wifi" : "espnow";
      if (r.latencyMs != ReceiverInfo::kUnknownLatency) o["latencyMs"] = r.latencyMs;
    }
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}

std::string configJson(const BridgeConfig& c) {
  JsonDocument doc;
  JsonObject source = doc["source"].to<JsonObject>();
  source["type"] = toString(c.source.type);
  source["host"] = c.source.host;
  source["port"] = c.source.effectivePort();
  source["hasPassword"] = !c.source.password.empty();
  doc["network"] = c.networkId;
  doc["name"] = c.name;
  doc["channel"] = c.channel;
  doc["bank"] = c.bank;
  JsonArray slots = doc["slots"].to<JsonArray>();
  for (std::size_t i = 0; i < kMaxReceivers; ++i) {
    const Assignment& a = c.assignments[i];
    JsonObject o = slots.add<JsonObject>();
    o["slot"] = i + 1;
    switch (a.kind) {
      case Assignment::Kind::None:
        o["kind"] = "none";
        break;
      case Assignment::Kind::Input:
        o["kind"] = "input";
        o["input"] = a.input;
        o["bus"] = a.bus.kind == BusKind::MixEffect ? "me" : a.bus.kind == BusKind::Aux ? "aux" : "main";
        o["index"] = a.bus.index + 1;
        break;
      case Assignment::Kind::ObsScenes: {
        o["kind"] = "scene";
        JsonArray scenes = o["scenes"].to<JsonArray>();
        for (const auto& sc : a.scenes) scenes.add(sc);
        break;
      }
    }
  }
  std::string out;
  serializeJson(doc, out);
  return out;
}

}  // namespace tally
