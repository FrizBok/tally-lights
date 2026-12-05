// Minimal socket layer for the hub: the same code on Windows (Winsock) and
// Linux/macOS (POSIX). Addresses are IPv4 in host order (0xC0A80A05 =
// 192.168.10.5).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <poll.h>
#endif

namespace net {

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket kInvalid = INVALID_SOCKET;
using PollFd = WSAPOLLFD;
#else
using Socket = int;
constexpr Socket kInvalid = -1;
using PollFd = pollfd;
#endif

// Call once at start (Winsock needs it; ignores SIGPIPE elsewhere).
bool init();
void closeSocket(Socket s);
bool setNonBlocking(Socket s);
// Waits for events on `fds` up to `timeoutMs`; returns the number ready.
int pollSockets(PollFd* fds, std::size_t count, int timeoutMs);

std::uint32_t monotonicMs();
void sleepMs(int ms);

// "10.77.0.1" or a host name -> address; false if it cannot be resolved.
bool resolve(const std::string& host, std::uint32_t& ip);
std::string ipToString(std::uint32_t ip);

// UDP socket bound to `bindIp:port` (bindIp 0 = all interfaces), with
// broadcast allowed. kInvalid on error.
Socket udpBind(std::uint32_t bindIp, std::uint16_t port);
bool udpSendTo(Socket s, std::uint32_t ip, std::uint16_t port, const void* data, std::size_t len);
// Returns bytes received (0 = nothing waiting, -1 = error).
int udpReceive(Socket s, void* buf, std::size_t cap, std::uint32_t& fromIp, std::uint16_t& fromPort);

// TCP: connect with a timeout (blocking socket afterwards), listen, accept.
Socket tcpConnect(std::uint32_t ip, std::uint16_t port, int timeoutMs);
Socket tcpListen(std::uint32_t bindIp, std::uint16_t port);
Socket tcpAccept(Socket listener, std::uint32_t& fromIp);
// Sends everything (blocking); false on error.
bool sendAll(Socket s, const void* data, std::size_t len);
// Returns bytes read (0 = peer closed, -1 = error or would block).
int receive(Socket s, void* buf, std::size_t cap);
bool wouldBlock();

}  // namespace net
