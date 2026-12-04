#include "source_runner.h"

#include <ETH.h>
#include <Network.h>
#include <NetworkClient.h>
#include <NetworkUdp.h>
#include <esp_random.h>

#include <algorithm>

namespace {

// Lets callers lock a FreeRTOS mutex for a scope.
class Lock {
 public:
  explicit Lock(SemaphoreHandle_t m) : m_(m) { xSemaphoreTake(m_, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(m_); }

 private:
  SemaphoreHandle_t m_;
};

constexpr std::uint32_t kReconnectDelayMs = 1000;
constexpr std::int32_t kConnectTimeoutMs = 1500;

}  // namespace

void SourceRunner::begin() {
  mutex_ = xSemaphoreCreateMutex();
  // Core 0 next to the network stack; the Arduino loop runs on core 1.
  xTaskCreatePinnedToCore(taskEntry, "source", 8192, this, 2, nullptr, 0);
}

void SourceRunner::configure(const tally::SourceConfig& config) {
  Lock lock(mutex_);
  config_ = config;
  ++configVersion_;
}

bool SourceRunner::fetch(std::uint32_t& version, tally::SourceSnapshot& out) {
  Lock lock(mutex_);
  if (version == snapshotVersion_) return false;
  out = snapshot_;
  version = snapshotVersion_;
  return true;
}

std::string SourceRunner::statusLine() {
  Lock lock(mutex_);
  return status_;
}

void SourceRunner::setStatus(const std::string& s) {
  Lock lock(mutex_);
  status_ = s;
}

bool SourceRunner::configChanged() {
  Lock lock(mutex_);
  return configVersion_ != runningConfigVersion_;
}

void SourceRunner::publish(const tally::SourceSession& session) { publish(session.snapshot()); }

void SourceRunner::publish(const tally::SourceSnapshot& snapshot) {
  Lock lock(mutex_);
  snapshot_ = snapshot;
  ++snapshotVersion_;
}

void SourceRunner::taskEntry(void* self) { static_cast<SourceRunner*>(self)->run(); }

void SourceRunner::run() {
  for (;;) {
    tally::SourceConfig cfg;
    {
      Lock lock(mutex_);
      cfg = config_;
      runningConfigVersion_ = configVersion_;
    }
    // Always publish a disconnected state when (re)starting.
    publish(tally::SourceSnapshot());

    if (cfg.type == tally::SourceType::None || cfg.host.empty()) {
      setStatus("no source configured");
    } else if (!ETH.linkUp() || !ETH.hasIP()) {
      setStatus("waiting for Ethernet");
    } else if (cfg.type == tally::SourceType::Atem) {
      runAtem(cfg);
    } else {
      runTcp(cfg);
    }
    if (!configChanged()) vTaskDelay(pdMS_TO_TICKS(kReconnectDelayMs));
  }
}

void SourceRunner::runAtem(const tally::SourceConfig& cfg) {
  IPAddress ip;
  if (!ip.fromString(cfg.host.c_str()) && !Network.hostByName(cfg.host.c_str(), ip)) {
    setStatus("ATEM: cannot resolve " + cfg.host);
    return;
  }
  NetworkUDP udp;
  if (!udp.begin(0)) {
    setStatus("ATEM: no UDP socket");
    return;
  }
  const std::uint16_t port = cfg.effectivePort();
  tally::AtemSession session;
  auto send = [&](const tally::Datagram& d) {
    udp.beginPacket(ip, port);
    udp.write(d.data(), d.size());
    udp.endPacket();
  };
  std::vector<tally::Datagram> replies;
  std::uint8_t buf[1500];
  bool wasConnected = false;
  setStatus("ATEM: connecting to " + cfg.host);

  while (!configChanged() && ETH.linkUp()) {
    const std::uint32_t now = millis();
    if (session.needsRestart(now)) {
      if (wasConnected) setStatus("ATEM: connection lost, retrying");
      wasConnected = false;
      send(session.start(now));
      publish(session);
    }
    int size;
    while ((size = udp.parsePacket()) > 0) {
      const int n = udp.read(buf, sizeof buf);
      if (n <= 0) break;
      replies.clear();
      session.onDatagram(buf, static_cast<std::size_t>(n), millis(), replies);
      for (const auto& r : replies) send(r);
    }
    if (session.takeChanged()) {
      publish(session);
      if (session.snapshot().connected && !wasConnected) {
        wasConnected = true;
        setStatus("ATEM: connected to " + session.productName() + " at " + cfg.host);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1));
  }
  udp.stop();
}

void SourceRunner::runTcp(const tally::SourceConfig& cfg) {
  const bool obs = cfg.type == tally::SourceType::Obs;
  const char* name = obs ? "OBS" : "vMix";
  const std::uint16_t port = cfg.effectivePort();
  setStatus(std::string(name) + ": connecting to " + cfg.host);

  NetworkClient client;
  if (!client.connect(cfg.host.c_str(), port, kConnectTimeoutMs)) {
    setStatus(std::string(name) + ": cannot connect to " + cfg.host + ":" + std::to_string(port));
    return;
  }
  client.setNoDelay(true);

  tally::VmixSession vmix;
  tally::ObsSession obsSession([] { return esp_random(); });
  obsSession.setPassword(cfg.password);
  tally::SourceSession& session = obs ? static_cast<tally::SourceSession&>(obsSession)
                                      : static_cast<tally::SourceSession&>(vmix);

  const std::string hello = obs ? obsSession.onConnected(cfg.host, port) : vmix.onConnected();
  client.write(reinterpret_cast<const std::uint8_t*>(hello.data()), hello.size());

  std::uint8_t buf[1024];
  bool wasConnected = false;
  while (!configChanged() && client.connected()) {
    int avail;
    while ((avail = client.available()) > 0) {
      const int n = client.read(buf, std::min<int>(avail, sizeof buf));
      if (n <= 0) break;
      if (obs) {
        const std::string out = obsSession.onData(buf, static_cast<std::size_t>(n));
        if (!out.empty()) client.write(reinterpret_cast<const std::uint8_t*>(out.data()), out.size());
      } else {
        vmix.onData(reinterpret_cast<const char*>(buf), static_cast<std::size_t>(n));
      }
    }
    if (session.takeChanged()) {
      publish(session);
      if (session.snapshot().connected && !wasConnected) {
        wasConnected = true;
        setStatus(std::string(name) + ": connected to " + cfg.host);
      }
    }
    if (obs && obsSession.shouldClose()) break;
    vTaskDelay(pdMS_TO_TICKS(2));
  }
  client.stop();
  if (!session.lastError().empty()) {
    setStatus(std::string(name) + ": " + session.lastError());
  } else {
    setStatus(std::string(name) + ": disconnected, retrying");
  }
}
