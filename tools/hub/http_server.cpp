#include "http_server.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace {

const char* reason(int status) {
  switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    default: return "Error";
  }
}

std::string lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

constexpr std::size_t kMaxRequest = 64 * 1024;

}  // namespace

bool HttpServer::listen(std::uint32_t bindIp, std::uint16_t port, Handler handler) {
  handler_ = std::move(handler);
  listener_ = net::tcpListen(bindIp, port);
  return listener_ != net::kInvalid;
}

void HttpServer::addPollFds(std::vector<net::PollFd>& fds) const {
  if (listener_ == net::kInvalid) return;
  net::PollFd p{};
  p.fd = listener_;
  p.events = POLLIN;
  fds.push_back(p);
  for (const Client& c : clients_) {
    net::PollFd q{};
    q.fd = c.socket;
    q.events = POLLIN;
    fds.push_back(q);
  }
}

void HttpServer::poll() {
  if (listener_ == net::kInvalid) return;
  for (;;) {
    Client c;
    c.socket = net::tcpAccept(listener_, c.ip);
    if (c.socket == net::kInvalid) break;
    c.since = net::monotonicMs();
    if (clients_.size() >= 16) {
      net::closeSocket(c.socket);
      continue;
    }
    clients_.push_back(c);
  }
  const std::uint32_t now = net::monotonicMs();
  for (Client& c : clients_) {
    char buf[4096];
    for (;;) {
      const int n = net::receive(c.socket, buf, sizeof buf);
      if (n > 0) {
        c.data.append(buf, static_cast<std::size_t>(n));
        if (c.data.size() > kMaxRequest) break;
        continue;
      }
      if (n == 0 || !net::wouldBlock()) {
        net::closeSocket(c.socket);  // peer closed or failed
        c.socket = net::kInvalid;
      }
      break;
    }
    if (c.socket == net::kInvalid) continue;
    if (tryAnswer(c) || c.data.size() > kMaxRequest || now - c.since > 5000) {
      net::closeSocket(c.socket);
      c.socket = net::kInvalid;
    }
  }
  clients_.erase(std::remove_if(clients_.begin(), clients_.end(),
                                [](const Client& c) { return c.socket == net::kInvalid; }),
                 clients_.end());
}

bool HttpServer::tryAnswer(Client& c) {
  const std::size_t headerEnd = c.data.find("\r\n\r\n");
  if (headerEnd == std::string::npos) return false;
  HttpRequest req;
  req.fromIp = c.ip;
  const std::size_t lineEnd = c.data.find("\r\n");
  const std::string first = c.data.substr(0, lineEnd);
  const std::size_t sp1 = first.find(' ');
  const std::size_t sp2 = first.find(' ', sp1 + 1);
  if (sp1 == std::string::npos || sp2 == std::string::npos) return true;  // garbage: close
  req.method = first.substr(0, sp1);
  req.path = first.substr(sp1 + 1, sp2 - sp1 - 1);
  const std::size_t q = req.path.find('?');
  if (q != std::string::npos) req.path.resize(q);

  std::size_t contentLength = 0;
  const std::string headers = lower(c.data.substr(lineEnd + 2, headerEnd - lineEnd - 2));
  const std::size_t cl = headers.find("content-length:");
  if (cl != std::string::npos) contentLength = std::strtoul(headers.c_str() + cl + 15, nullptr, 10);
  if (c.data.size() < headerEnd + 4 + contentLength) return false;  // body still coming
  req.body = c.data.substr(headerEnd + 4, contentLength);

  const HttpResponse res = handler_(req);
  std::string out = "HTTP/1.1 " + std::to_string(res.status) + " " + reason(res.status) + "\r\n";
  out += "Content-Type: " + res.contentType + "\r\n";
  out += "Content-Length: " + std::to_string(res.body.size()) + "\r\n";
  out += "Cache-Control: no-store\r\n";
  // Same as the station: other stations' pages read this API (text/plain
  // requests, no preflight).
  out += "Access-Control-Allow-Origin: *\r\n";
  out += "Connection: close\r\n\r\n";
  out += res.body;
  net::sendAll(c.socket, out.data(), out.size());
  return true;
}
