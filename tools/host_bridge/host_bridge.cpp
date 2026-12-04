// Runs the bridge's source sessions on a Linux/macOS PC against a real
// switcher or one of the simulators in tools/sim. Prints one JSON line per
// state change. Used by the integration tests and for manual checks:
//
//   host_bridge atem 192.168.10.240
//   host_bridge vmix 127.0.0.1 8099
//   host_bridge obs 127.0.0.1 4455 mypassword
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <ArduinoJson.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>
#include <string>

#include "sources/atem_session.h"
#include "sources/obs_session.h"
#include "sources/vmix_session.h"

using namespace tally;

namespace {

std::uint32_t nowMs() {
  using namespace std::chrono;
  return static_cast<std::uint32_t>(
      duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

bool resolve(const std::string& host, std::uint16_t port, int type, sockaddr_storage& out,
             socklen_t& len) {
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = type;
  addrinfo* res = nullptr;
  if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0) return false;
  std::memcpy(&out, res->ai_addr, res->ai_addrlen);
  len = res->ai_addrlen;
  freeaddrinfo(res);
  return true;
}

void printSnapshot(const SourceSnapshot& s) {
  JsonDocument doc;
  doc["connected"] = s.connected;
  JsonArray program = doc["program"].to<JsonArray>();
  JsonArray preview = doc["preview"].to<JsonArray>();
  for (std::size_t i = 1; i < s.inputTally.size(); ++i) {
    if (s.inputTally[i] == TallyState::Program) program.add(i);
    if (s.inputTally[i] == TallyState::Preview) preview.add(i);
  }
  JsonArray me = doc["me"].to<JsonArray>();
  for (const auto& m : s.mixEffects) {
    JsonArray e = me.add<JsonArray>();
    e.add(m.program);
    e.add(m.preview);
  }
  JsonArray aux = doc["aux"].to<JsonArray>();
  for (auto a : s.auxSources) aux.add(a);
  doc["obsProgram"] = s.programScene;
  doc["obsPreview"] = s.previewScene;
  std::string line;
  serializeJson(doc, line);
  std::fputs((line + "\n").c_str(), stdout);
  std::fflush(stdout);
}

int runAtem(const std::string& host, std::uint16_t port) {
  sockaddr_storage addr;
  socklen_t addrLen;
  if (!resolve(host, port, SOCK_DGRAM, addr, addrLen)) return 2;
  const int fd = socket(AF_INET, SOCK_DGRAM, 0);
  AtemSession session;
  auto send = [&](const Datagram& d) {
    sendto(fd, d.data(), d.size(), 0, reinterpret_cast<sockaddr*>(&addr), addrLen);
  };
  for (;;) {
    if (session.needsRestart(nowMs())) send(session.start(nowMs()));
    pollfd p{fd, POLLIN, 0};
    if (poll(&p, 1, 10) > 0) {
      std::uint8_t buf[2048];
      const ssize_t n = recv(fd, buf, sizeof buf, 0);
      if (n > 0) {
        std::vector<Datagram> replies;
        session.onDatagram(buf, static_cast<std::size_t>(n), nowMs(), replies);
        for (const auto& r : replies) send(r);
      }
    }
    if (session.takeChanged()) printSnapshot(session.snapshot());
  }
}

int connectTcp(const std::string& host, std::uint16_t port) {
  sockaddr_storage addr;
  socklen_t addrLen;
  if (!resolve(host, port, SOCK_STREAM, addr, addrLen)) return -1;
  const int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (connect(fd, reinterpret_cast<sockaddr*>(&addr), addrLen) != 0) {
    close(fd);
    return -1;
  }
  return fd;
}

void sendAll(int fd, const std::string& s) {
  std::size_t off = 0;
  while (off < s.size()) {
    const ssize_t n = send(fd, s.data() + off, s.size() - off, MSG_NOSIGNAL);
    if (n <= 0) return;
    off += static_cast<std::size_t>(n);
  }
}

// Shared reconnect loop for the TCP based sessions.
template <typename OnConnect, typename OnData, typename OnClose, typename Session>
int runTcp(const std::string& host, std::uint16_t port, Session& session, OnConnect onConnect,
           OnData onData, OnClose onClose) {
  for (;;) {
    const int fd = connectTcp(host, port);
    if (fd < 0) {
      usleep(1000 * 1000);
      continue;
    }
    sendAll(fd, onConnect());
    for (;;) {
      pollfd p{fd, POLLIN, 0};
      if (poll(&p, 1, 50) > 0) {
        char buf[2048];
        const ssize_t n = recv(fd, buf, sizeof buf, 0);
        if (n <= 0) break;
        const std::string reply = onData(buf, static_cast<std::size_t>(n));
        if (!reply.empty()) sendAll(fd, reply);
      }
      if (session.takeChanged()) printSnapshot(session.snapshot());
      if (onClose()) break;
    }
    close(fd);
    session.onDisconnected();
    if (session.takeChanged()) printSnapshot(session.snapshot());
    usleep(500 * 1000);
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "usage: %s <atem|vmix|obs> <host> [port] [password]\n", argv[0]);
    return 2;
  }
  SourceType type;
  if (!parseSourceType(argv[1], type) || type == SourceType::None) {
    std::fprintf(stderr, "unknown source type %s\n", argv[1]);
    return 2;
  }
  const std::string host = argv[2];
  const std::uint16_t port =
      argc > 3 ? static_cast<std::uint16_t>(std::atoi(argv[3])) : defaultPort(type);

  if (type == SourceType::Atem) return runAtem(host, port);
  if (type == SourceType::Vmix) {
    VmixSession s;
    return runTcp(
        host, port, s, [&] { return s.onConnected(); },
        [&](const char* d, std::size_t n) {
          s.onData(d, n);
          return std::string();
        },
        [] { return false; });
  }
  std::random_device rd;
  ObsSession s([&rd] { return static_cast<std::uint32_t>(rd()); });
  if (argc > 4) s.setPassword(argv[4]);
  return runTcp(
      host, port, s, [&] { return s.onConnected(host, port); },
      [&](const char* d, std::size_t n) {
        return s.onData(reinterpret_cast<const std::uint8_t*>(d), n);
      },
      [&] { return s.shouldClose(); });
}
