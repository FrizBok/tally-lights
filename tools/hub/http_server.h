// Tiny HTTP/1.1 server for the hub's web page and JSON API. One request per
// connection (Connection: close), small bodies, polled from the main loop.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "net.h"

struct HttpRequest {
  std::string method;
  std::string path;  // without query string
  std::string body;
  std::uint32_t fromIp = 0;
  bool fromLocalhost() const { return fromIp == 0x7F000001; }
};

struct HttpResponse {
  int status = 200;
  std::string contentType = "application/json";
  std::string body;
};

class HttpServer {
 public:
  using Handler = std::function<HttpResponse(const HttpRequest&)>;

  bool listen(std::uint32_t bindIp, std::uint16_t port, Handler handler);
  // Adds the server's sockets to `fds` (call before net::pollSockets).
  void addPollFds(std::vector<net::PollFd>& fds) const;
  // Accepts and answers what is ready.
  void poll();
  bool listening() const { return listener_ != net::kInvalid; }

 private:
  struct Client {
    net::Socket socket = net::kInvalid;
    std::uint32_t ip = 0;
    std::string data;
    std::uint32_t since = 0;
  };
  bool tryAnswer(Client& c);

  net::Socket listener_ = net::kInvalid;
  Handler handler_;
  std::vector<Client> clients_;
};
