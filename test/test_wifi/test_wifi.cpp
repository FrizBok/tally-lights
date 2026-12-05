#include <unity.h>

#include "station_group.h"
#include "wifi_settings.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static void test_mode_needs_a_network() {
  WifiSettings w;
  ReceiverSettings r;
  WifiCommandResult res = applyWifiCommand("mode wifi", w, r);
  TEST_ASSERT_TRUE(res.recognized);
  TEST_ASSERT_FALSE(res.error.empty());
  TEST_ASSERT_EQUAL(static_cast<int>(LinkMode::EspNow), static_cast<int>(r.link));

  TEST_ASSERT_TRUE(applyWifiCommand("wifi ssid Tally Netz", w, r).error.empty());
  res = applyWifiCommand("mode wifi", w, r);
  TEST_ASSERT_TRUE(res.error.empty());
  TEST_ASSERT_TRUE(res.restartNeeded);
  TEST_ASSERT_EQUAL(static_cast<int>(LinkMode::Wifi), static_cast<int>(r.link));
  TEST_ASSERT_FALSE(applyWifiCommand("mode wifi", w, r).restartNeeded);  // already
  // In Wi-Fi mode a network change waits for a restart, so lines can follow.
  WifiCommandResult ssid = applyWifiCommand("wifi ssid Anderes", w, r);
  TEST_ASSERT_FALSE(ssid.restartNeeded);
  TEST_ASSERT_TRUE(ssid.applyOnRestart);
  TEST_ASSERT_TRUE(applyWifiCommand("mode espnow", w, r).restartNeeded);
  TEST_ASSERT_FALSE(applyWifiCommand("wifi ssid Drittes", w, r).applyOnRestart);
  TEST_ASSERT_FALSE(applyWifiCommand("mode lora", w, r).error.empty());
}

static void test_ssid_and_password_keep_spaces() {
  WifiSettings w;
  ReceiverSettings r;
  applyWifiCommand("wifi ssid   Regie 2 Tally  ", w, r);
  TEST_ASSERT_EQUAL_STRING("Regie 2 Tally", w.ssid.c_str());
  TEST_ASSERT_TRUE(applyWifiCommand("wifi pass geheim mit leer", w, r).error.empty());
  TEST_ASSERT_EQUAL_STRING("geheim mit leer", w.password.c_str());
  TEST_ASSERT_FALSE(applyWifiCommand("wifi pass kurz", w, r).error.empty());
  TEST_ASSERT_EQUAL_STRING("geheim mit leer", w.password.c_str());
  applyWifiCommand("wifi pass -", w, r);
  TEST_ASSERT_TRUE(w.password.empty());
  TEST_ASSERT_FALSE(applyWifiCommand("wifi ssid", w, r).error.empty());
  TEST_ASSERT_FALSE(applyWifiCommand("wifi ssid 123456789012345678901234567890123", w, r).error.empty());
}

static void test_fixed_address_is_checked() {
  WifiSettings w;
  ReceiverSettings r;
  TEST_ASSERT_TRUE(applyWifiCommand("wifi ip 10.77.0.21 255.255.255.0 10.77.0.1", w, r).error.empty());
  std::uint32_t ip = 0;
  parseIp("10.77.0.21", ip);
  TEST_ASSERT_EQUAL_HEX32(ip, w.ip);
  TEST_ASSERT_FALSE(applyWifiCommand("wifi ip 10.77.0.21 255.0.255.0 10.77.0.1", w, r).error.empty());
  TEST_ASSERT_FALSE(applyWifiCommand("wifi ip 10.77.0.21 255.255.255.0 10.78.0.1", w, r).error.empty());
  TEST_ASSERT_FALSE(applyWifiCommand("wifi ip 10.77.0 255.255.255.0 10.77.0.1", w, r).error.empty());
  TEST_ASSERT_EQUAL_HEX32(ip, w.ip);  // unchanged after errors
  applyWifiCommand("wifi ip dhcp", w, r);
  TEST_ASSERT_EQUAL(0, w.ip);
}

static void test_hub_and_power() {
  WifiSettings w;
  ReceiverSettings r;
  TEST_ASSERT_TRUE(applyWifiCommand("hub 10.77.0.1", w, r).error.empty());
  TEST_ASSERT_EQUAL(kHubPort, w.hubPort);
  TEST_ASSERT_TRUE(applyWifiCommand("hub 10.77.0.1 9000", w, r).error.empty());
  TEST_ASSERT_EQUAL(9000, w.hubPort);
  TEST_ASSERT_FALSE(applyWifiCommand("hub 10.77.0.1 70000", w, r).error.empty());
  TEST_ASSERT_FALSE(applyWifiCommand("hub pc.local", w, r).error.empty());
  applyWifiCommand("hub auto", w, r);
  TEST_ASSERT_EQUAL(0, w.hubIp);
  TEST_ASSERT_EQUAL(kHubPort, w.hubPort);

  WifiCommandResult res = applyWifiCommand("wifi power full", w, r);
  TEST_ASSERT_TRUE(res.error.empty());
  TEST_ASSERT_FALSE(res.restartNeeded);
  TEST_ASSERT_EQUAL(static_cast<int>(WifiPower::Full), static_cast<int>(w.power));
  TEST_ASSERT_FALSE(applyWifiCommand("wifi power turbo", w, r).error.empty());
}

static void test_other_lines_are_not_ours() {
  WifiSettings w;
  ReceiverSettings r;
  TEST_ASSERT_FALSE(applyWifiCommand("info", w, r).recognized);
  TEST_ASSERT_FALSE(applyWifiCommand("id 3", w, r).recognized);
  TEST_ASSERT_FALSE(applyWifiCommand("", w, r).recognized);
}

static void test_describe_hides_password() {
  WifiSettings w;
  ReceiverSettings r;
  applyWifiCommand("wifi ssid Tally", w, r);
  applyWifiCommand("wifi pass supergeheim", w, r);
  applyWifiCommand("mode wifi", w, r);
  const std::string d = describeWifi(w, r);
  TEST_ASSERT_TRUE(d.find("mode wifi") != std::string::npos);
  TEST_ASSERT_TRUE(d.find("\"Tally\"") != std::string::npos);
  TEST_ASSERT_TRUE(d.find("password set") != std::string::npos);
  TEST_ASSERT_TRUE(d.find("supergeheim") == std::string::npos);
  TEST_ASSERT_TRUE(d.find("hub auto") != std::string::npos);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_mode_needs_a_network);
  RUN_TEST(test_ssid_and_password_keep_spaces);
  RUN_TEST(test_fixed_address_is_checked);
  RUN_TEST(test_hub_and_power);
  RUN_TEST(test_other_lines_are_not_ours);
  RUN_TEST(test_describe_hides_password);
  return UNITY_END();
}
