#include <unity.h>

#include <ArduinoJson.h>

#include "web_api.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static void test_config_json_hides_password() {
  BridgeConfig c = BridgeConfig::defaults();
  applyConfigText(c, "source obs 10.0.0.2\npassword topsecret\nassign 2 scene A|B\nassign 3 input 5 me 2\nunassign 4\n");
  const std::string json = configJson(c);
  TEST_ASSERT_TRUE(json.find("topsecret") == std::string::npos);
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, json));
  TEST_ASSERT_EQUAL_STRING("obs", doc["source"]["type"]);
  TEST_ASSERT_EQUAL(4455, doc["source"]["port"].as<int>());
  TEST_ASSERT_TRUE(doc["source"]["hasPassword"].as<bool>());
  TEST_ASSERT_EQUAL(16, doc["slots"].size());
  TEST_ASSERT_EQUAL_STRING("input", doc["slots"][0]["kind"]);
  TEST_ASSERT_EQUAL_STRING("main", doc["slots"][0]["bus"]);
  TEST_ASSERT_EQUAL_STRING("B", doc["slots"][1]["scenes"][1]);
  TEST_ASSERT_EQUAL_STRING("me", doc["slots"][2]["bus"]);
  TEST_ASSERT_EQUAL(2, doc["slots"][2]["index"].as<int>());
  TEST_ASSERT_EQUAL_STRING("none", doc["slots"][3]["kind"]);
}

static void test_status_json() {
  BridgeConfig c = BridgeConfig::defaults();
  applyConfigText(c, "source atem 10.0.0.9\nchannel 6\n");
  TallyFrame f;
  f.setState(1, TallyState::Program);
  f.setState(2, TallyState::Preview);
  ReceiverRegistry reg;
  StatusFrame st;
  st.receiverId = 1;
  st.batteryPercent = 77;
  st.firmwareVersion = 0x0003;
  reg.onStatus({1, 2, 3, 4, 5, 6}, st, -55, 9000);
  st.flags = StatusFrame::kFlagUsbPack | StatusFrame::kFlagOnBuffer | StatusFrame::kFlagWifi;
  st.hasEcho = true;
  st.echoStamp = 9400;
  st.echoAgeMs = 60;
  reg.onStatus({1, 2, 3, 4, 5, 7}, st, -60, 9500);

  BridgeStatus s;
  s.firmware = "0.3";
  s.ethernet = "192.168.10.20";
  s.sourceStatus = "ATEM: connected";
  s.sourceConnected = true;
  s.radioOk = true;
  s.uptimeMs = 10000;
  s.frame = &f;
  s.receivers = &reg;
  s.bank = 2;
  PeerStation peer;
  parseIp("192.168.10.21", peer.ip);
  peer.name = "Regie 1";
  peer.bank = 1;
  peer.channel = 1;
  const std::vector<PeerStation> group{peer};
  s.group = &group;
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, statusJson(s, c)));
  TEST_ASSERT_EQUAL_STRING("atem", doc["source"]["type"]);
  TEST_ASSERT_EQUAL(6, doc["radio"]["channel"].as<int>());
  TEST_ASSERT_EQUAL(16, doc["tally"].size());
  TEST_ASSERT_EQUAL(2, doc["bank"]["bank"].as<int>());
  TEST_ASSERT_EQUAL(17, doc["bank"]["first"].as<int>());
  TEST_ASSERT_TRUE(doc["bank"]["auto"].as<bool>());
  TEST_ASSERT_EQUAL(1, doc["group"].size());
  TEST_ASSERT_EQUAL_STRING("192.168.10.21", doc["group"][0]["ip"]);
  TEST_ASSERT_EQUAL(1, doc["group"][0]["bank"].as<int>());
  TEST_ASSERT_EQUAL_STRING("program", doc["tally"][0]);
  TEST_ASSERT_EQUAL_STRING("preview", doc["tally"][1]);
  TEST_ASSERT_EQUAL(2, doc["receivers"].size());
  TEST_ASSERT_EQUAL_STRING("01:02:03:04:05:06", doc["receivers"][0]["mac"]);
  TEST_ASSERT_TRUE(doc["receivers"][0]["duplicate"].as<bool>());
  TEST_ASSERT_EQUAL(77, doc["receivers"][0]["batteryPercent"].as<int>());
  TEST_ASSERT_EQUAL_STRING("0.3", doc["receivers"][0]["firmware"]);
  TEST_ASSERT_EQUAL(1, doc["receivers"][0]["seenAgo"].as<int>());
  TEST_ASSERT_EQUAL_STRING("battery", doc["receivers"][0]["power"]);
  TEST_ASSERT_FALSE(doc["receivers"][0]["onBuffer"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("pack", doc["receivers"][1]["power"]);
  TEST_ASSERT_TRUE(doc["receivers"][1]["onBuffer"].as<bool>());
  TEST_ASSERT_EQUAL_STRING("espnow", doc["receivers"][0]["link"]);
  TEST_ASSERT_TRUE(doc["receivers"][0]["latencyMs"].isNull());
  TEST_ASSERT_EQUAL_STRING("wifi", doc["receivers"][1]["link"]);
  TEST_ASSERT_EQUAL(40, doc["receivers"][1]["latencyMs"].as<int>());
  TEST_ASSERT_EQUAL_STRING("station", doc["kind"]);
  s.hub = true;
  TEST_ASSERT_FALSE(deserializeJson(doc, statusJson(s, c)));
  TEST_ASSERT_EQUAL_STRING("hub", doc["kind"]);
  TEST_ASSERT_EQUAL_STRING("wifi", doc["radio"]["link"]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_config_json_hides_password);
  RUN_TEST(test_status_json);
  return UNITY_END();
}
