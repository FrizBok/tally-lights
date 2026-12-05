#include "wifi_link.h"

#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_wifi.h>

namespace wifi_link {
namespace {

WiFiUDP udp;
bool udpOpen = false;
bool wasConnected = false;
bool powerSave = false;
std::uint16_t listenPort = tally::kHubPort;
tally::WifiSettings cfg;
std::uint32_t lastAttemptMs = 0;

IPAddress toIp(std::uint32_t ip) {
  return IPAddress(static_cast<std::uint8_t>(ip >> 24), static_cast<std::uint8_t>(ip >> 16),
                   static_cast<std::uint8_t>(ip >> 8), static_cast<std::uint8_t>(ip));
}

std::uint32_t fromIp(const IPAddress& a) {
  return (static_cast<std::uint32_t>(a[0]) << 24) | (static_cast<std::uint32_t>(a[1]) << 16) |
         (static_cast<std::uint32_t>(a[2]) << 8) | a[3];
}

void connectNow() {
  lastAttemptMs = millis();
  if (cfg.password.empty()) {
    WiFi.begin(cfg.ssid.c_str());
  } else {
    WiFi.begin(cfg.ssid.c_str(), cfg.password.c_str());
  }
}

}  // namespace

bool begin(const tally::WifiSettings& settings) {
  cfg = settings;
  listenPort = tally::kHubPort;
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);  // our own settings live in Preferences
  WiFi.setAutoReconnect(true);
  // 2.4 GHz b/g/n; the S3 has no 5 GHz radio.
  esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  if (cfg.ip != 0) {
    WiFi.config(toIp(cfg.ip), toIp(cfg.gateway), toIp(cfg.mask), toIp(cfg.gateway));
  }
  // Start listening at full power; main.cpp switches to modem sleep when
  // the camera is idle (adaptive) or always (save).
  setPowerSave(false);
  if (!cfg.configured()) return false;
  connectNow();
  return true;
}

void poll(std::uint32_t nowMs) {
  const bool up = WiFi.status() == WL_CONNECTED;
  if (up && !wasConnected) {
    udpOpen = udp.begin(listenPort) == 1;
    Serial.printf("wifi: connected to \"%s\", ip %s, %d dBm%s\n", cfg.ssid.c_str(),
                  WiFi.localIP().toString().c_str(), WiFi.RSSI(), udpOpen ? "" : ", UDP FAILED");
    // Power save is reset by a reconnect on some cores; apply it again.
    esp_wifi_set_ps(powerSave ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
  } else if (!up && wasConnected) {
    Serial.println("wifi: connection lost, reconnecting");
    if (udpOpen) udp.stop();
    udpOpen = false;
    lastAttemptMs = nowMs;
  }
  wasConnected = up;
  // Auto-reconnect covers short drops; start over if it has given up.
  if (!up && cfg.configured() && nowMs - lastAttemptMs > 15000) {
    WiFi.disconnect();
    connectNow();
  }
}

bool connected() { return wasConnected && udpOpen; }

std::uint32_t localIp() { return connected() ? fromIp(WiFi.localIP()) : 0; }

std::int8_t rssi() { return connected() ? static_cast<std::int8_t>(WiFi.RSSI()) : 0; }

bool receive(Datagram& out) {
  if (!connected()) return false;
  const int size = udp.parsePacket();
  if (size <= 0) return false;
  if (size > static_cast<int>(sizeof out.data)) {
    // Not one of ours: read it away and ignore it.
    std::uint8_t junk[64];
    while (udp.read(junk, sizeof junk) > 0) {
    }
    return false;
  }
  const int n = udp.read(out.data, sizeof out.data);
  if (n <= 0) return false;
  out.len = static_cast<std::uint8_t>(n);
  out.fromIp = fromIp(udp.remoteIP());
  out.fromPort = udp.remotePort();
  return true;
}

bool sendTo(std::uint32_t ip, std::uint16_t port, const std::uint8_t* data, std::size_t len) {
  if (!connected()) return false;
  if (!udp.beginPacket(toIp(ip), port)) return false;
  udp.write(data, len);
  return udp.endPacket() == 1;
}

bool broadcast(std::uint16_t port, const std::uint8_t* data, std::size_t len) {
  if (!connected()) return false;
  // Subnet broadcast: some access points drop 255.255.255.255.
  const std::uint32_t ip = fromIp(WiFi.localIP());
  const std::uint32_t mask = fromIp(WiFi.subnetMask());
  return sendTo((ip & mask) | ~mask, port, data, len);
}

void setPowerSave(bool on) {
  powerSave = on;
  esp_wifi_set_ps(on ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);
}

void printScan() {
  const int n = WiFi.scanNetworks();
  if (n <= 0) {
    Serial.println("wifi scan: no networks found");
    return;
  }
  for (int i = 0; i < n; ++i) {
    Serial.printf("wifi scan: \"%s\" channel %d, %d dBm%s\n", WiFi.SSID(i).c_str(), WiFi.channel(i),
                  WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? ", open" : "");
  }
  WiFi.scanDelete();
}

tally::MacAddress ownMac() {
  tally::MacAddress mac{};
  esp_wifi_get_mac(WIFI_IF_STA, mac.data());
  return mac;
}

}  // namespace wifi_link
