#include "obs_session.h"

#include <ArduinoJson.h>

#include "../util/base64.h"
#include "../util/sha256.h"

namespace tally {

std::string ObsSession::authString(const std::string& password, const std::string& salt,
                                   const std::string& challenge) {
  const std::string secret = base64Encode(Sha256::hash(password + salt));
  return base64Encode(Sha256::hash(secret + challenge));
}

std::string ObsSession::onConnected(const std::string& host, std::uint16_t port) {
  studioMode_ = false;
  haveProgram_ = false;
  authFailed_ = false;
  snapshot_.programScene.clear();
  snapshot_.previewScene.clear();
  setConnected(false);
  return ws_.handshakeRequest(host, port);
}

void ObsSession::onDisconnected() { setConnected(false); }

std::string ObsSession::onData(const std::uint8_t* data, std::size_t len) {
  std::string out;
  ws_.onData(
      data, len, [&](const std::string& msg) { handleMessage(msg, out); }, out);
  if (ws_.failed()) fail("websocket: " + ws_.error());
  if (ws_.closed()) fail("closed by OBS");
  return out;
}

std::string ObsSession::request(const char* type, const char* id) {
  JsonDocument doc;
  doc["op"] = 6;
  doc["d"]["requestType"] = type;
  doc["d"]["requestId"] = id;
  std::string json;
  serializeJson(doc, json);
  return ws_.textFrame(json);
}

void ObsSession::setScene(std::string& slot, const std::string& name) {
  if (slot != name) {
    slot = name;
    markChanged();
  }
}

void ObsSession::handleMessage(const std::string& json, std::string& out) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return;  // ignore what we cannot parse
  const int op = doc["op"] | -1;
  JsonVariantConst d = doc["d"];

  switch (op) {
    case 0: {  // Hello
      JsonDocument identify;
      identify["op"] = 1;
      identify["d"]["rpcVersion"] = 1;
      identify["d"]["eventSubscriptions"] = kEventSubscriptions;
      JsonVariantConst auth = d["authentication"];
      if (!auth.isNull()) {
        if (password_.empty()) {
          authFailed_ = true;
          fail("OBS requires a password");
          return;
        }
        identify["d"]["authentication"] =
            authString(password_, auth["salt"] | "", auth["challenge"] | "");
      }
      std::string s;
      serializeJson(identify, s);
      out += ws_.textFrame(s);
      break;
    }
    case 2:  // Identified
      // Program last: its answer marks the session as connected, by then
      // studio mode and preview are known.
      out += request("GetStudioModeEnabled", "studio");
      out += request("GetCurrentPreviewScene", "preview");
      out += request("GetCurrentProgramScene", "program");
      break;
    case 5: {  // Event
      const std::string type = d["eventType"] | "";
      JsonVariantConst data = d["eventData"];
      if (type == "CurrentProgramSceneChanged") {
        setScene(snapshot_.programScene, data["sceneName"] | "");
      } else if (type == "CurrentPreviewSceneChanged") {
        if (studioMode_) setScene(snapshot_.previewScene, data["sceneName"] | "");
      } else if (type == "StudioModeStateChanged") {
        studioMode_ = data["studioModeEnabled"] | false;
        if (studioMode_) {
          out += request("GetCurrentPreviewScene", "preview");
        } else {
          setScene(snapshot_.previewScene, "");
        }
      }
      break;
    }
    case 7: {  // RequestResponse
      const std::string id = d["requestId"] | "";
      const bool ok = d["requestStatus"]["result"] | false;
      JsonVariantConst r = d["responseData"];
      if (id == "studio" && ok) {
        studioMode_ = r["studioModeEnabled"] | false;
      } else if (id == "program" && ok) {
        // sceneName since 5.5, currentProgramSceneName before (deprecated).
        std::string name = r["sceneName"] | "";
        if (name.empty()) name = r["currentProgramSceneName"] | "";
        setScene(snapshot_.programScene, name);
        haveProgram_ = true;
        setConnected(true);
      } else if (id == "preview") {
        std::string name;
        if (ok) {
          name = r["sceneName"] | "";
          if (name.empty()) name = r["currentPreviewSceneName"] | "";
        }
        // Fails outside studio mode: no preview then.
        setScene(snapshot_.previewScene, name);
      }
      break;
    }
    default:
      break;
  }
}

}  // namespace tally
