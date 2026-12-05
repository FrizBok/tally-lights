#include "web_ui.h"

#include <ArduinoJson.h>
#include <WebServer.h>

// Created by board_build.embed_txtfiles in platformio.ini.
extern const char webIndexStart[] asm("_binary_web_index_html_start");
extern const char webIndexEnd[] asm("_binary_web_index_html_end");

namespace web_ui {
namespace {

WebServer server(80);
Handlers h;

void sendJson(int code, const std::string& body) {
  server.sendHeader("Cache-Control", "no-store");
  // The page of one station also shows the other stations on the same mixer
  // and reads their /api/status. Requests use text/plain, so no preflight.
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(code, "application/json", body.c_str());
}

}  // namespace

void begin(const Handlers& handlers) {
  h = handlers;
  server.on("/", HTTP_GET, [] {
    // embed_txtfiles appends a terminating zero.
    server.send_P(200, "text/html; charset=utf-8", webIndexStart, webIndexEnd - webIndexStart - 1);
  });
  server.on("/api/status", HTTP_GET, [] { sendJson(200, h.status()); });
  server.on("/api/config", HTTP_GET, [] { sendJson(200, h.config()); });
  server.on("/api/config", HTTP_POST, [] {
    const std::vector<std::string> errors = h.applyConfig(server.arg("plain").c_str());
    JsonDocument doc;
    JsonArray arr = doc["errors"].to<JsonArray>();
    for (const auto& e : errors) arr.add(e);
    std::string out;
    serializeJson(doc, out);
    sendJson(errors.empty() ? 200 : 400, out);
  });
  server.on("/api/command", HTTP_POST, [] {
    const std::string error = h.command(server.arg("plain").c_str());
    JsonDocument doc;
    doc["ok"] = error.empty();
    if (!error.empty()) doc["error"] = error;
    std::string out;
    serializeJson(doc, out);
    sendJson(error.empty() ? 200 : 400, out);
  });
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  server.begin();
}

void poll() { server.handleClient(); }

}  // namespace web_ui
