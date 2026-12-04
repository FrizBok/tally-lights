#include "espnow_link.h"

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#include <cstring>

namespace espnow_link {
namespace {

QueueHandle_t queue = nullptr;
volatile std::uint32_t dropped = 0;
const std::uint8_t kBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void onReceive(const esp_now_recv_info_t* info, const std::uint8_t* data, int len) {
  if (len <= 0 || len > static_cast<int>(tally::kMaxFrameSize)) return;
  RadioPacket p;
  std::memcpy(p.from.data(), info->src_addr, 6);
  p.rssi = info->rx_ctrl ? static_cast<std::int8_t>(info->rx_ctrl->rssi) : 0;
  p.len = static_cast<std::uint8_t>(len);
  std::memcpy(p.data, data, len);
  if (xQueueSend(queue, &p, 0) != pdTRUE) ++dropped;
}

}  // namespace

bool begin(std::uint8_t channel, bool longRange) {
  if (queue == nullptr) queue = xQueueCreate(16, sizeof(RadioPacket));
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  if (longRange) {
    esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_LR);
  } else {
    esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N);
  }
  // Keep the radio listening all the time; power save would add latency.
  esp_wifi_set_ps(WIFI_PS_NONE);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  if (!setChannel(channel)) return false;
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onReceive);
  esp_now_peer_info_t peer = {};
  std::memcpy(peer.peer_addr, kBroadcast, 6);
  peer.channel = 0;  // follow the current channel
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  return esp_now_add_peer(&peer) == ESP_OK;
}

bool setChannel(std::uint8_t channel) {
  return esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE) == ESP_OK;
}

bool broadcast(const std::uint8_t* data, std::size_t len) {
  return esp_now_send(kBroadcast, data, len) == ESP_OK;
}

bool receive(RadioPacket& out) {
  return queue != nullptr && xQueueReceive(queue, &out, 0) == pdTRUE;
}

tally::MacAddress ownMac() {
  tally::MacAddress mac{};
  esp_wifi_get_mac(WIFI_IF_STA, mac.data());
  return mac;
}

std::uint32_t droppedPackets() { return dropped; }

}  // namespace espnow_link
