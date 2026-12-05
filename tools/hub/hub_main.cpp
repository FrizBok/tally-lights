// Tally hub for Windows (and Linux/macOS): the PC takes the station's job
// for receivers in Wi-Fi mode. Connects to the mixer (ATEM, vMix, OBS),
// computes the tally with the station's code (tally_core) and sends it to
// every receiver by UDP unicast on port 7468. Same web page as the station
// on http://localhost:8080, plus the USB setup page on /setup.
//
//   tally_hub [--config <file>] [--web-port <n>] [--no-tray]
//
// Settings live in %APPDATA%\TallyHub\hub.conf (Windows) or
// ~/.config/tally-hub/hub.conf: the station's configuration lines
// (source, assign, bank, network, key, ...) plus the hub's own:
//
//   hub-bind 10.77.0.1        address of the network card in the tally network
//                             (UDP only there; default: all cards)
//   hub-broadcast 10.77.0.255 where pairing offers go (default 255.255.255.255)
//   hub-web 8080              port of the web page
//   hub-ssid Tally            Wi-Fi name the setup page suggests
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <ArduinoJson.h>
#include <tally_core.h>

#include "http_server.h"
#include "net.h"
#include "source_thread.h"
#include "tray.h"

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

extern const char kIndexHtml[];
extern const std::size_t kIndexHtmlSize;
extern const char kSetupHtml[];
extern const std::size_t kSetupHtmlSize;

namespace {

struct HubSettings {
  std::uint32_t bindIp = 0;          // 0 = all interfaces
  std::uint32_t broadcast = 0xFFFFFFFF;
  std::uint16_t webPort = 8080;
  std::string ssid;
};

std::string configPath;
tally::BridgeConfig config;
HubSettings hubSettings;
std::unique_ptr<tally::HubCore> hub;
SourceThread source;
tally::SourceSnapshot snapshot;
std::uint32_t snapshotVersion = 0;
net::Socket udp = net::kInvalid;
HttpServer http;
std::uint32_t startMs = 0;
bool quit = false;

std::mutex consoleMutex;
std::deque<std::string> consoleLines;

std::string version() {
  return "Hub " + std::to_string(tally::kFirmwareMajor) + "." + std::to_string(tally::kFirmwareMinor);
}

std::uint32_t now() { return net::monotonicMs() - startMs; }

std::string defaultConfigPath() {
#ifdef _WIN32
  const char* appdata = std::getenv("APPDATA");
  std::string dir = std::string(appdata ? appdata : ".") + "\\TallyHub";
  _mkdir(dir.c_str());
  return dir + "\\hub.conf";
#else
  const char* xdg = std::getenv("XDG_CONFIG_HOME");
  const char* home = std::getenv("HOME");
  std::string base = xdg ? xdg : std::string(home ? home : ".") + "/.config";
  mkdir(base.c_str(), 0755);
  const std::string dir = base + "/tally-hub";
  mkdir(dir.c_str(), 0755);
  return dir + "/hub.conf";
#endif
}

// Hub lines ("hub-..."); returns an error text, empty on success.
std::string applyHubLine(HubSettings& h, const std::string& line, bool& recognized) {
  std::istringstream in(line);
  std::string word, arg;
  in >> word;
  recognized = word.rfind("hub-", 0) == 0;
  if (!recognized) return std::string();
  std::getline(in, arg);
  const std::size_t start = arg.find_first_not_of(' ');
  arg = start == std::string::npos ? std::string() : arg.substr(start);
  std::uint32_t ip = 0;
  if (word == "hub-bind") {
    if (arg == "all" || arg.empty()) {
      h.bindIp = 0;
    } else if (tally::parseIp(arg, ip)) {
      h.bindIp = ip;
    } else {
      return "hub-bind <address>|all";
    }
  } else if (word == "hub-broadcast") {
    if (!tally::parseIp(arg, ip)) return "hub-broadcast <address>";
    h.broadcast = ip;
  } else if (word == "hub-web") {
    const int port = std::atoi(arg.c_str());
    if (port < 1 || port > 65535) return "hub-web <port>";
    h.webPort = static_cast<std::uint16_t>(port);
  } else if (word == "hub-ssid") {
    if (arg.size() > 32) return "hub-ssid <name, up to 32 characters>";
    h.ssid = arg;
  } else {
    return "unknown hub setting";
  }
  return std::string();
}

std::string serializeHub(const HubSettings& h) {
  std::string out;
  out += "hub-bind " + (h.bindIp ? tally::ipToString(h.bindIp) : std::string("all")) + "\n";
  out += "hub-broadcast " + tally::ipToString(h.broadcast) + "\n";
  out += "hub-web " + std::to_string(h.webPort) + "\n";
  if (!h.ssid.empty()) out += "hub-ssid " + h.ssid + "\n";
  return out;
}

bool save() {
  std::ofstream f(configPath, std::ios::trunc);
  if (!f) return false;
  f << tally::serializeConfig(config) << serializeHub(hubSettings);
  return static_cast<bool>(f);
}

std::uint32_t random32() {
  static std::random_device rd;
  return static_cast<std::uint32_t>(rd());
}

void load() {
  config = tally::BridgeConfig::defaults();
  config.name = "PC-Hub";
  std::ifstream f(configPath);
  std::string line;
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty() || line[0] == '#') continue;
    bool hubLine = false;
    const std::string e = applyHubLine(hubSettings, line, hubLine);
    if (!hubLine) {
      const std::string ce = tally::applyConfigLine(config, line);
      if (!ce.empty()) std::fprintf(stderr, "%s: %s: %s\n", configPath.c_str(), line.c_str(), ce.c_str());
    } else if (!e.empty()) {
      std::fprintf(stderr, "%s: %s: %s\n", configPath.c_str(), line.c_str(), e.c_str());
    }
  }
  if (tally::needsNetwork(config)) {
    // Own network id and key, like a new station. Channel is unused.
    tally::createNetwork(config, random32, 1);
    std::printf("new hub network %u\n", config.networkId);
    save();
  }
}

bool openUdp() {
  net::closeSocket(udp);
  udp = net::udpBind(hubSettings.bindIp, tally::kHubPort);
  if (udp == net::kInvalid) {
    std::fprintf(stderr, "ERROR: cannot open UDP port %u on %s\n", tally::kHubPort,
                 hubSettings.bindIp ? tally::ipToString(hubSettings.bindIp).c_str() : "all interfaces");
    return false;
  }
  return true;
}

void sendOut(const std::vector<tally::OutDatagram>& out) {
  if (udp == net::kInvalid) return;
  for (const auto& d : out) {
    if (d.broadcast) {
      net::udpSendTo(udp, hubSettings.broadcast, tally::kHubPort, d.data.data(), d.data.size());
    } else {
      net::udpSendTo(udp, d.to.ip, d.to.port, d.data.data(), d.data.size());
    }
  }
}

std::string runCommand(const std::string& line, bool& recognized) {
  if (line == "standby on" || line == "standby off") {
    recognized = true;
    hub->setStandby(line == "standby on");
    return std::string();
  }
  std::vector<tally::OutDatagram> out;
  const std::string e = hub->command(line, now(), out, recognized);
  sendOut(out);
  return e;
}

// Applies station configuration lines (web page, console) to a copy first.
std::vector<std::string> applyConfigLines(const std::string& body) {
  tally::BridgeConfig candidate = config;
  std::vector<std::string> errors;
  std::istringstream in(body);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty()) continue;
    const std::string e = tally::applyConfigLine(candidate, line);
    if (!e.empty()) errors.push_back(line + ": " + e);
  }
  if (!errors.empty()) return errors;
  const tally::SourceConfig before = config.source;
  config = candidate;
  if (config.source.type != before.type || config.source.host != before.host ||
      config.source.port != before.port || config.source.password != before.password) {
    source.configure(config.source);
  }
  hub->setConfig(config);
  if (!save()) errors.push_back("saving " + configPath + " failed");
  return errors;
}

std::string localAddress() {
  return hubSettings.bindIp ? tally::ipToString(hubSettings.bindIp) : std::string("alle Netzwerkkarten");
}

std::string statusJson() {
  tally::BridgeStatus s;
  s.firmware = version();
  s.ethernet = localAddress();
  s.sourceStatus = source.statusLine();
  s.sourceConnected = snapshot.connected;
  s.radioOk = udp != net::kInvalid;
  s.uptimeMs = now();
  s.pairingSeconds = (hub->pairing().remainingMs(s.uptimeMs) + 999) / 1000;
  s.frame = &hub->frame();
  s.receivers = &hub->receivers();
  s.bank = hub->frame().bank;
  static const std::vector<tally::PeerStation> noGroup;
  s.group = &noGroup;
  s.hub = true;
  return tally::statusJson(s, config);
}

std::string jsonErrors(const std::vector<std::string>& errors) {
  JsonDocument doc;
  JsonArray arr = doc["errors"].to<JsonArray>();
  for (const auto& e : errors) arr.add(e);
  std::string out;
  serializeJson(doc, out);
  return out;
}

HttpResponse handle(const HttpRequest& req) {
  HttpResponse res;
  if (req.method == "GET" && (req.path == "/" || req.path == "/index.html")) {
    res.contentType = "text/html; charset=utf-8";
    res.body.assign(kIndexHtml, kIndexHtmlSize);
  } else if (req.method == "GET" && req.path == "/setup") {
    res.contentType = "text/html; charset=utf-8";
    res.body.assign(kSetupHtml, kSetupHtmlSize);
  } else if (req.method == "GET" && req.path == "/api/status") {
    res.body = statusJson();
  } else if (req.method == "GET" && req.path == "/api/config") {
    res.body = tally::configJson(config);
  } else if (req.method == "POST" && req.path == "/api/config") {
    const std::vector<std::string> errors = applyConfigLines(req.body);
    res.status = errors.empty() ? 200 : 400;
    res.body = jsonErrors(errors);
  } else if (req.method == "POST" && req.path == "/api/command") {
    bool recognized = false;
    const std::string e = runCommand(req.body, recognized);
    JsonDocument doc;
    doc["ok"] = e.empty();
    if (!e.empty()) doc["error"] = e;
    serializeJson(doc, res.body);
    res.status = e.empty() ? 200 : 400;
  } else if (req.path == "/api/setup" || req.path == "/api/hub") {
    // Network key and hub settings: only for the setup page on this PC.
    if (!req.fromLocalhost()) {
      res.status = 403;
      res.body = "{\"error\":\"only from this PC (localhost)\"}";
      return res;
    }
    if (req.method == "POST" && req.path == "/api/hub") {
      HubSettings h = hubSettings;
      std::vector<std::string> errors;
      std::istringstream in(req.body);
      std::string line;
      while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        bool recognized = false;
        const std::string e = applyHubLine(h, line, recognized);
        if (!recognized) errors.push_back(line + ": not a hub setting");
        else if (!e.empty()) errors.push_back(line + ": " + e);
      }
      if (errors.empty()) {
        const bool rebind = h.bindIp != hubSettings.bindIp;
        hubSettings = h;
        if (rebind) openUdp();
        if (!save()) errors.push_back("saving failed");
      }
      res.status = errors.empty() ? 200 : 400;
      res.body = jsonErrors(errors);
      return res;
    }
    JsonDocument doc;
    doc["network"] = config.networkId;
    doc["key"] = tally::keyToHex(config.key);
    doc["hub"] = hubSettings.bindIp ? tally::ipToString(hubSettings.bindIp) : std::string();
    doc["port"] = tally::kHubPort;
    doc["ssid"] = hubSettings.ssid;
    doc["webPort"] = hubSettings.webPort;
    serializeJson(doc, res.body);
  } else {
    res.status = 404;
    res.contentType = "text/plain";
    res.body = "not found";
  }
  return res;
}

void printReceivers() {
  const std::uint32_t t = now();
  if (hub->receivers().all().empty()) {
    std::printf("no receivers heard yet\n");
    return;
  }
  for (const auto& r : hub->receivers().all()) {
    tally::Endpoint e;
    const bool known = hub->endpointOf(r.mac, t, e);
    std::printf("%-3s %s  %-15s %3u%%  %4d dBm  %s ms  fw %u.%u%s\n",
                r.id ? std::to_string(r.id).c_str() : "--", tally::macToString(r.mac).c_str(),
                known ? tally::ipToString(e.ip).c_str() : "-", r.batteryPercent == 255 ? 0 : r.batteryPercent,
                r.rssiAtReceiver,
                r.latencyMs == tally::ReceiverInfo::kUnknownLatency ? "?" : std::to_string(r.latencyMs).c_str(),
                r.firmwareVersion >> 8, r.firmwareVersion & 0xFF, r.online(t) ? "" : "  OFFLINE");
  }
}

void handleConsoleLine(const std::string& line) {
  if (line.empty()) return;
  if (line == "help") {
    std::printf(
        "commands: status | receivers | show | pair | pair stop | standby on|off | quit |\n"
        "  identify|renumber|brightness|replace|unpair ... (as on the station) |\n"
        "  source <atem|vmix|obs|none> <host> [port] | password <text> | bank <1-3> |\n"
        "  assign <slot> input <n> [me <n>|aux <n>] | assign <slot> scene <a>|<b> | unassign <slot> |\n"
        "  hub-bind <address>|all | hub-broadcast <address> | hub-web <port> | hub-ssid <name>\n");
  } else if (line == "quit" || line == "exit") {
    quit = true;
  } else if (line == "status") {
    std::printf("%s, UDP %u on %s, web http://localhost:%u/\n", version().c_str(), tally::kHubPort,
                localAddress().c_str(), hubSettings.webPort);
    std::printf("source: %s\n", source.statusLine().c_str());
    std::printf("network %u, bank %u%s\n", config.networkId, hub->frame().bank,
                hub->standby() ? ", STANDBY" : "");
  } else if (line == "receivers") {
    printReceivers();
  } else if (line == "show") {
    std::printf("%s%s", tally::serializeConfig(config).c_str(), serializeHub(hubSettings).c_str());
  } else {
    bool hubLine = false;
    HubSettings h = hubSettings;
    std::string e = applyHubLine(h, line, hubLine);
    if (hubLine) {
      if (e.empty()) {
        const bool rebind = h.bindIp != hubSettings.bindIp;
        const bool webChanged = h.webPort != hubSettings.webPort;
        hubSettings = h;
        if (rebind) openUdp();
        save();
        std::printf("saved%s\n", webChanged ? " (web port: restart the hub)" : "");
      } else {
        std::printf("error: %s\n", e.c_str());
      }
      return;
    }
    bool recognized = false;
    e = runCommand(line, recognized);
    if (!recognized) {
      const std::vector<std::string> errors = applyConfigLines(line);
      std::printf("%s\n", errors.empty() ? "saved" : ("error: " + errors.front()).c_str());
      return;
    }
    std::printf("%s\n", e.empty() ? "ok" : ("error: " + e).c_str());
  }
  std::fflush(stdout);
}

void consoleReader() {
  std::string line;
  while (std::getline(std::cin, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::lock_guard<std::mutex> lock(consoleMutex);
    consoleLines.push_back(line);
  }
}

}  // namespace

int main(int argc, char** argv) {
  bool useTray = true;
  int webPortArg = 0;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--config" && i + 1 < argc) {
      configPath = argv[++i];
    } else if (a == "--web-port" && i + 1 < argc) {
      webPortArg = std::atoi(argv[++i]);
    } else if (a == "--no-tray") {
      useTray = false;
    } else {
      std::printf("usage: %s [--config <file>] [--web-port <n>] [--no-tray]\n", argv[0]);
      return a == "--help" || a == "-h" ? 0 : 2;
    }
  }
  if (!net::init()) {
    std::fprintf(stderr, "ERROR: network init failed\n");
    return 1;
  }
  startMs = net::monotonicMs();
  if (configPath.empty()) configPath = defaultConfigPath();
  load();
  if (webPortArg > 0) hubSettings.webPort = static_cast<std::uint16_t>(webPortArg);

  hub.reset(new tally::HubCore(config));
  openUdp();
  if (!http.listen(0, hubSettings.webPort, handle)) {
    std::fprintf(stderr, "ERROR: cannot open web port %u\n", hubSettings.webPort);
  }
  source.configure(config.source);
  source.start();
  std::printf("%s: config %s, network %u, UDP %u on %s, web http://localhost:%u/\n",
              version().c_str(), configPath.c_str(), config.networkId, tally::kHubPort,
              localAddress().c_str(), hubSettings.webPort);
  std::printf("type 'help' for commands\n");
  std::fflush(stdout);

  const std::string uiUrl = "http://localhost:" + std::to_string(hubSettings.webPort) + "/";
  if (useTray) {
    tray::begin([&](tray::Action a) {
      switch (a) {
        case tray::Action::OpenUi: tray::openUrl(uiUrl); break;
        case tray::Action::OpenSetup: tray::openUrl(uiUrl + "setup"); break;
        case tray::Action::ToggleStandby: hub->setStandby(!hub->standby()); break;
        case tray::Action::Quit: quit = true; break;
      }
    });
  }
  std::thread(consoleReader).detach();

  std::uint32_t lastPrune = 0, lastTray = 0;
  std::vector<net::PollFd> fds;
  std::vector<tally::OutDatagram> out;
  std::uint8_t buf[2048];
  while (!quit) {
    fds.clear();
    if (udp != net::kInvalid) {
      net::PollFd p{};
      p.fd = udp;
      p.events = POLLIN;
      fds.push_back(p);
    }
    http.addPollFds(fds);
    net::pollSockets(fds.data(), fds.size(), 2);

    const std::uint32_t t = now();
    if (source.fetch(snapshotVersion, snapshot)) hub->setSnapshot(snapshot);
    out.clear();
    if (udp != net::kInvalid) {
      std::uint32_t ip = 0;
      std::uint16_t port = 0;
      int n;
      while ((n = net::udpReceive(udp, buf, sizeof buf, ip, port)) > 0) {
        hub->onDatagram({ip, port}, buf, static_cast<std::size_t>(n), t, out);
      }
    }
    hub->poll(t, out);
    sendOut(out);
    http.poll();

    std::deque<std::string> lines;
    {
      std::lock_guard<std::mutex> lock(consoleMutex);
      lines.swap(consoleLines);
    }
    for (const auto& l : lines) handleConsoleLine(l);

    if (t - lastPrune > 60000) {
      lastPrune = t;
      hub->prune(t);
    }
    if (useTray) {
      tray::pump();
      if (t - lastTray > 1000) {
        lastTray = t;
        std::size_t online = 0;
        for (const auto& r : hub->receivers().all()) online += r.online(t) ? 1 : 0;
        const std::string text = std::string(snapshot.connected ? "Mischer verbunden" : "Mischer getrennt") +
                                 ", " + std::to_string(online) + " Tallys" +
                                 (hub->standby() ? ", Standby" : "");
        tray::setStatus(text, snapshot.connected, hub->standby());
      }
    }
  }
  if (useTray) tray::end();
  source.stop();
  net::closeSocket(udp);
  return 0;
}
