#include "source_thread.h"

#include <random>
#include <vector>

#include "net.h"

void SourceThread::start() { thread_ = std::thread([this] { run(); }); }

void SourceThread::stop() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
}

void SourceThread::configure(const tally::SourceConfig& config) {
  std::lock_guard<std::mutex> lock(mutex_);
  config_ = config;
  ++configVersion_;
}

bool SourceThread::fetch(std::uint32_t& version, tally::SourceSnapshot& out) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (version == snapshotVersion_) return false;
  out = snapshot_;
  version = snapshotVersion_;
  return true;
}

std::string SourceThread::statusLine() {
  std::lock_guard<std::mutex> lock(mutex_);
  return status_;
}

bool SourceThread::configChanged() {
  std::lock_guard<std::mutex> lock(mutex_);
  return stop_ || configVersion_ != runningVersion_;
}

void SourceThread::setStatus(const std::string& s) {
  std::lock_guard<std::mutex> lock(mutex_);
  status_ = s;
}

void SourceThread::publish(const tally::SourceSnapshot& s) {
  std::lock_guard<std::mutex> lock(mutex_);
  snapshot_ = s;
  ++snapshotVersion_;
}

void SourceThread::run() {
  while (!stop_) {
    tally::SourceConfig cfg;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      cfg = config_;
      runningVersion_ = configVersion_;
    }
    publish(tally::SourceSnapshot());
    if (cfg.type == tally::SourceType::None || cfg.host.empty()) {
      setStatus("no source configured");
    } else if (cfg.type == tally::SourceType::Atem) {
      runAtem(cfg);
    } else {
      runTcp(cfg);
    }
    // Wait a second before reconnecting, unless the configuration changed.
    for (int i = 0; i < 20 && !configChanged(); ++i) net::sleepMs(50);
  }
}

void SourceThread::runAtem(const tally::SourceConfig& cfg) {
  std::uint32_t ip = 0;
  if (!net::resolve(cfg.host, ip)) {
    setStatus("ATEM: cannot resolve " + cfg.host);
    return;
  }
  net::Socket s = net::udpBind(0, 0);
  if (s == net::kInvalid) {
    setStatus("ATEM: no UDP socket");
    return;
  }
  const std::uint16_t port = cfg.effectivePort();
  tally::AtemSession session;
  auto send = [&](const tally::Datagram& d) { net::udpSendTo(s, ip, port, d.data(), d.size()); };
  std::vector<tally::Datagram> replies;
  std::uint8_t buf[2048];
  bool wasConnected = false;
  setStatus("ATEM: connecting to " + cfg.host);
  while (!configChanged()) {
    const std::uint32_t now = net::monotonicMs();
    if (session.needsRestart(now)) {
      if (wasConnected) setStatus("ATEM: connection lost, retrying");
      wasConnected = false;
      send(session.start(now));
      publish(session.snapshot());
    }
    net::PollFd p{};
    p.fd = s;
    p.events = POLLIN;
    if (net::pollSockets(&p, 1, 5) > 0) {
      std::uint32_t fromIp = 0;
      std::uint16_t fromPort = 0;
      int n;
      while ((n = net::udpReceive(s, buf, sizeof buf, fromIp, fromPort)) > 0) {
        if (fromIp != ip) continue;
        replies.clear();
        session.onDatagram(buf, static_cast<std::size_t>(n), net::monotonicMs(), replies);
        for (const auto& r : replies) send(r);
      }
    }
    if (session.takeChanged()) {
      publish(session.snapshot());
      if (session.snapshot().connected && !wasConnected) {
        wasConnected = true;
        setStatus("ATEM: connected to " + session.productName() + " at " + cfg.host);
      }
    }
  }
  net::closeSocket(s);
}

void SourceThread::runTcp(const tally::SourceConfig& cfg) {
  const bool obs = cfg.type == tally::SourceType::Obs;
  const std::string name = obs ? "OBS" : "vMix";
  const std::uint16_t port = cfg.effectivePort();
  std::uint32_t ip = 0;
  if (!net::resolve(cfg.host, ip)) {
    setStatus(name + ": cannot resolve " + cfg.host);
    return;
  }
  setStatus(name + ": connecting to " + cfg.host);
  net::Socket s = net::tcpConnect(ip, port, 1500);
  if (s == net::kInvalid) {
    setStatus(name + ": cannot connect to " + cfg.host + ":" + std::to_string(port));
    return;
  }
  net::setNonBlocking(s);

  std::random_device rd;
  tally::VmixSession vmix;
  tally::ObsSession obsSession([&rd] { return static_cast<std::uint32_t>(rd()); });
  obsSession.setPassword(cfg.password);
  tally::SourceSession& session = obs ? static_cast<tally::SourceSession&>(obsSession)
                                      : static_cast<tally::SourceSession&>(vmix);
  const std::string hello = obs ? obsSession.onConnected(cfg.host, port) : vmix.onConnected();
  bool ok = net::sendAll(s, hello.data(), hello.size());

  std::uint8_t buf[4096];
  bool wasConnected = false;
  while (ok && !configChanged()) {
    net::PollFd p{};
    p.fd = s;
    p.events = POLLIN;
    if (net::pollSockets(&p, 1, 20) > 0) {
      const int n = net::receive(s, buf, sizeof buf);
      if (n == 0 || (n < 0 && !net::wouldBlock())) break;  // closed or failed
      if (n > 0) {
        if (obs) {
          const std::string out = obsSession.onData(buf, static_cast<std::size_t>(n));
          if (!out.empty()) ok = net::sendAll(s, out.data(), out.size());
        } else {
          vmix.onData(reinterpret_cast<const char*>(buf), static_cast<std::size_t>(n));
        }
      }
    }
    if (session.takeChanged()) {
      publish(session.snapshot());
      if (session.snapshot().connected && !wasConnected) {
        wasConnected = true;
        setStatus(name + ": connected to " + cfg.host);
      }
    }
    if (obs && obsSession.shouldClose()) break;
  }
  net::closeSocket(s);
  if (!session.lastError().empty()) {
    setStatus(name + ": " + session.lastError());
  } else {
    setStatus(name + ": disconnected, retrying");
  }
}
