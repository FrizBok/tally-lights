#include "net.h"

#include <chrono>
#include <cstring>
#include <thread>

#ifndef _WIN32
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace net {
namespace {

sockaddr_in makeAddr(std::uint32_t ip, std::uint16_t port) {
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = htonl(ip);
  return a;
}

#ifdef _WIN32
constexpr int kNoSignal = 0;
#else
constexpr int kNoSignal = MSG_NOSIGNAL;
#endif

}  // namespace

bool init() {
#ifdef _WIN32
  WSADATA wsa;
  return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
#else
  std::signal(SIGPIPE, SIG_IGN);
  return true;
#endif
}

void closeSocket(Socket s) {
  if (s == kInvalid) return;
#ifdef _WIN32
  closesocket(s);
#else
  close(s);
#endif
}

bool setNonBlocking(Socket s) {
#ifdef _WIN32
  u_long on = 1;
  return ioctlsocket(s, FIONBIO, &on) == 0;
#else
  const int flags = fcntl(s, F_GETFL, 0);
  return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

static bool setBlocking(Socket s) {
#ifdef _WIN32
  u_long off = 0;
  return ioctlsocket(s, FIONBIO, &off) == 0;
#else
  const int flags = fcntl(s, F_GETFL, 0);
  return flags >= 0 && fcntl(s, F_SETFL, flags & ~O_NONBLOCK) == 0;
#endif
}

int pollSockets(PollFd* fds, std::size_t count, int timeoutMs) {
  if (count == 0) {
    sleepMs(timeoutMs);
    return 0;
  }
#ifdef _WIN32
  return WSAPoll(fds, static_cast<ULONG>(count), timeoutMs);
#else
  return poll(fds, static_cast<nfds_t>(count), timeoutMs);
#endif
}

std::uint32_t monotonicMs() {
  using namespace std::chrono;
  return static_cast<std::uint32_t>(
      duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

bool resolve(const std::string& host, std::uint32_t& ip) {
  addrinfo hints{};
  hints.ai_family = AF_INET;
  addrinfo* res = nullptr;
  if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || res == nullptr) return false;
  ip = ntohl(reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr.s_addr);
  freeaddrinfo(res);
  return true;
}

std::string ipToString(std::uint32_t ip) {
  return std::to_string(ip >> 24) + "." + std::to_string((ip >> 16) & 0xFF) + "." +
         std::to_string((ip >> 8) & 0xFF) + "." + std::to_string(ip & 0xFF);
}

Socket udpBind(std::uint32_t bindIp, std::uint16_t port) {
  Socket s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s == kInvalid) return kInvalid;
  int on = 1;
  setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&on), sizeof on);
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof on);
  const sockaddr_in a = makeAddr(bindIp, port);
  if (bind(s, reinterpret_cast<const sockaddr*>(&a), sizeof a) != 0 || !setNonBlocking(s)) {
    closeSocket(s);
    return kInvalid;
  }
  return s;
}

bool udpSendTo(Socket s, std::uint32_t ip, std::uint16_t port, const void* data, std::size_t len) {
  const sockaddr_in a = makeAddr(ip, port);
  return sendto(s, static_cast<const char*>(data), static_cast<int>(len), 0,
                reinterpret_cast<const sockaddr*>(&a), sizeof a) == static_cast<int>(len);
}

int udpReceive(Socket s, void* buf, std::size_t cap, std::uint32_t& fromIp, std::uint16_t& fromPort) {
  sockaddr_in a{};
  socklen_t alen = sizeof a;
  const int n = static_cast<int>(recvfrom(s, static_cast<char*>(buf), static_cast<int>(cap), 0,
                                          reinterpret_cast<sockaddr*>(&a), &alen));
  if (n < 0) return wouldBlock() ? 0 : -1;
  fromIp = ntohl(a.sin_addr.s_addr);
  fromPort = ntohs(a.sin_port);
  return n;
}

Socket tcpConnect(std::uint32_t ip, std::uint16_t port, int timeoutMs) {
  Socket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == kInvalid) return kInvalid;
  setNonBlocking(s);
  const sockaddr_in a = makeAddr(ip, port);
  if (connect(s, reinterpret_cast<const sockaddr*>(&a), sizeof a) != 0 && !wouldBlock()) {
#ifndef _WIN32
    if (errno != EINPROGRESS) {
      closeSocket(s);
      return kInvalid;
    }
#else
    closeSocket(s);
    return kInvalid;
#endif
  }
  PollFd p{};
  p.fd = s;
  p.events = POLLOUT;
  if (pollSockets(&p, 1, timeoutMs) <= 0 || (p.revents & (POLLERR | POLLHUP))) {
    closeSocket(s);
    return kInvalid;
  }
  int err = 0;
  socklen_t elen = sizeof err;
  getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&err), &elen);
  if (err != 0) {
    closeSocket(s);
    return kInvalid;
  }
  setBlocking(s);
  int on = 1;
  setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on), sizeof on);
  return s;
}

Socket tcpListen(std::uint32_t bindIp, std::uint16_t port) {
  Socket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == kInvalid) return kInvalid;
  int on = 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&on), sizeof on);
  const sockaddr_in a = makeAddr(bindIp, port);
  if (bind(s, reinterpret_cast<const sockaddr*>(&a), sizeof a) != 0 || listen(s, 8) != 0 ||
      !setNonBlocking(s)) {
    closeSocket(s);
    return kInvalid;
  }
  return s;
}

Socket tcpAccept(Socket listener, std::uint32_t& fromIp) {
  sockaddr_in a{};
  socklen_t alen = sizeof a;
  Socket s = accept(listener, reinterpret_cast<sockaddr*>(&a), &alen);
  if (s == kInvalid) return kInvalid;
  fromIp = ntohl(a.sin_addr.s_addr);
  setNonBlocking(s);
  return s;
}

bool sendAll(Socket s, const void* data, std::size_t len) {
  const char* p = static_cast<const char*>(data);
  std::size_t off = 0;
  int spins = 0;
  while (off < len) {
    const int n = static_cast<int>(send(s, p + off, static_cast<int>(len - off), kNoSignal));
    if (n > 0) {
      off += static_cast<std::size_t>(n);
      continue;
    }
    // Non-blocking web sockets: wait a moment for room, give up after ~2 s.
    if (n < 0 && wouldBlock() && ++spins < 2000) {
      sleepMs(1);
      continue;
    }
    return false;
  }
  return true;
}

int receive(Socket s, void* buf, std::size_t cap) {
  return static_cast<int>(recv(s, static_cast<char*>(buf), static_cast<int>(cap), 0));
}

bool wouldBlock() {
#ifdef _WIN32
  const int e = WSAGetLastError();
  return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
#else
  return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINPROGRESS;
#endif
}

}  // namespace net
