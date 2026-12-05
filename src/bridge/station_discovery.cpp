#include "station_discovery.h"

#include <Arduino.h>
#include <ESPmDNS.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace station_discovery {
namespace {

bool started = false;
Announcement current;
bool announced = false;
SemaphoreHandle_t lock = nullptr;
struct Seen {
  tally::PeerStation peer;
  std::uint32_t lastSeenMs = 0;
};
std::vector<Seen> seen;  // guarded by lock
std::uint32_t resultVersion = 0;

std::string txt(int i, const char* key) { return MDNS.txt(i, key).c_str(); }

void queryTask(void*) {
  for (;;) {
    const int n = MDNS.queryService("tally", "tcp");
    const std::uint32_t now = millis();
    std::vector<tally::PeerStation> found;
    for (int i = 0; i < n; ++i) {
      const IPAddress a = MDNS.address(i);
      tally::PeerStation p;
      p.ip = (static_cast<std::uint32_t>(a[0]) << 24) | (static_cast<std::uint32_t>(a[1]) << 16) |
             (static_cast<std::uint32_t>(a[2]) << 8) | a[3];
      if (p.ip == 0) continue;
      p.name = txt(i, "name");
      p.bank = static_cast<std::uint8_t>(std::atoi(txt(i, "bank").c_str()));
      p.bankAuto = txt(i, "auto") != "0";
      p.channel = static_cast<std::uint8_t>(std::atoi(txt(i, "ch").c_str()));
      if (!tally::parseSourceType(txt(i, "src"), p.sourceType)) p.sourceType = tally::SourceType::None;
      p.sourceHost = txt(i, "host");
      found.push_back(p);
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    for (const auto& p : found) {
      bool updated = false;
      for (auto& s : seen) {
        if (s.peer.ip == p.ip) {
          s.peer = p;
          s.lastSeenMs = now;
          updated = true;
        }
      }
      if (!updated) seen.push_back({p, now});
    }
    for (auto it = seen.begin(); it != seen.end();) {
      it = now - it->lastSeenMs > kForgetMs ? seen.erase(it) : it + 1;
    }
    ++resultVersion;
    xSemaphoreGive(lock);
    vTaskDelay(pdMS_TO_TICKS(kQueryMs));
  }
}

void setTxt() {
  char num[8];
  std::snprintf(num, sizeof num, "%u", current.bank);
  MDNS.addServiceTxt("tally", "tcp", "bank", static_cast<const char*>(num));
  MDNS.addServiceTxt("tally", "tcp", "auto", current.bankAuto ? "1" : "0");
  std::snprintf(num, sizeof num, "%u", current.channel);
  MDNS.addServiceTxt("tally", "tcp", "ch", static_cast<const char*>(num));
  MDNS.addServiceTxt("tally", "tcp", "src", tally::toString(current.sourceType));
  MDNS.addServiceTxt("tally", "tcp", "host", current.sourceHost.c_str());
  MDNS.addServiceTxt("tally", "tcp", "name", current.name.c_str());
}

}  // namespace

void poll(bool hasIp, std::uint16_t networkId) {
  if (started || !hasIp) return;
  char host[24];
  std::snprintf(host, sizeof host, "tally-%u", networkId);
  if (!MDNS.begin(host)) return;
  MDNS.addService("tally", "tcp", 80);
  MDNS.addService("http", "tcp", 80);
  started = true;
  if (announced) setTxt();
  lock = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(queryTask, "mdns-query", 6144, nullptr, 1, nullptr, 0);
  Serial.printf("mDNS: %s.local, looking for other stations\n", host);
}

void announce(const Announcement& a) {
  const bool same = announced && a.bank == current.bank && a.bankAuto == current.bankAuto &&
                    a.channel == current.channel && a.sourceType == current.sourceType &&
                    a.sourceHost == current.sourceHost && a.name == current.name;
  if (same) return;
  current = a;
  announced = true;
  if (started) setTxt();
}

std::vector<tally::PeerStation> peers(std::uint32_t& version) {
  std::vector<tally::PeerStation> out;
  if (!lock) {
    version = 0;
    return out;
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  for (const auto& s : seen) out.push_back(s.peer);
  version = resultVersion;
  xSemaphoreGive(lock);
  return out;
}

}  // namespace station_discovery
