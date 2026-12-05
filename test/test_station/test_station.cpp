#include <unity.h>

#include "bridge_config.h"
#include "quadrature.h"
#include "station_ui.h"

using namespace tally;

void setUp() {}
void tearDown() {}

static const MacAddress kCam3 = {0x24, 0x6F, 0x28, 0, 0, 3};
static const MacAddress kCam1 = {0x24, 0x6F, 0x28, 0, 0, 1};

static StationView view() {
  StationView v;
  v.ip = "192.168.10.20";
  v.sourceName = "ATEM";
  v.sourceConnected = true;
  v.radioOk = true;
  v.stationName = "Regie";
  v.networkId = 4321;
  v.channel = 6;
  v.firmware = "0.8";
  StationReceiver a;
  a.mac = kCam3;
  a.id = 3;
  a.online = true;
  a.batteryPercent = 80;
  a.rssi = -61;
  a.brightness = 102;
  StationReceiver b;
  b.mac = kCam1;
  b.id = 1;
  b.online = true;
  b.batteryPercent = 55;
  b.rssi = -70;
  b.brightness = 102;
  v.receivers = {a, b};
  v.tally[2] = TallyState::Program;
  return v;
}

static void test_home_shows_source_and_name() {
  StationUi ui;
  const StationView v = view();
  const Screen s = ui.screen(v, 0);
  TEST_ASSERT_EQUAL(static_cast<int>(Screen::Kind::Home), static_cast<int>(s.kind));
  TEST_ASSERT_EQUAL_STRING("ATEM ok  K6", s.title.c_str());
  TEST_ASSERT_EQUAL_STRING("Regie  192.168.10.20", s.footer.c_str());
  TEST_ASSERT_FALSE(s.footerAlert);
}

static void test_home_footer_warns_by_priority() {
  StationUi ui;
  StationView v = view();
  v.receivers[1].batteryPercent = 12;
  TEST_ASSERT_EQUAL_STRING("Kam 1 Akku 12%", ui.screen(v, 0).footer.c_str());
  TEST_ASSERT_TRUE(ui.screen(v, 0).footerAlert);
  v.receivers[0].online = false;
  TEST_ASSERT_EQUAL_STRING("Kam 3 offline", ui.screen(v, 0).footer.c_str());
  v.receivers[1].onBuffer = true;
  TEST_ASSERT_EQUAL_STRING("Kam 1: Pack tauschen!", ui.screen(v, 0).footer.c_str());
  v.pairingSeconds = 42;
  TEST_ASSERT_EQUAL_STRING("Pairing 0:42", ui.screen(v, 0).footer.c_str());
}

static void test_pair_button_toggles_pairing() {
  StationUi ui;
  StationView v = view();
  ui.onPairButton(v, 0);
  auto a = ui.takeActions();
  TEST_ASSERT_EQUAL(1, a.size());
  TEST_ASSERT_EQUAL(static_cast<int>(StationActionType::StartPairing), static_cast<int>(a[0].type));
  TEST_ASSERT_EQUAL(static_cast<int>(StationUi::Page::Pairing), static_cast<int>(ui.page()));

  v.pairingSeconds = 55;
  v.paired.push_back({kCam3, 3, 100});
  const Screen s = ui.screen(v, 100);
  TEST_ASSERT_EQUAL_STRING("Pairing 0:55", s.title.c_str());
  TEST_ASSERT_EQUAL_STRING("Kam 3 gekoppelt", s.lines.back().c_str());
  // The pairing page does not time out while the window is open.
  ui.poll(v, StationUi::kIdleMs + 1000);
  TEST_ASSERT_EQUAL(static_cast<int>(StationUi::Page::Pairing), static_cast<int>(ui.page()));

  ui.onPairButton(v, 200);
  a = ui.takeActions();
  TEST_ASSERT_EQUAL(static_cast<int>(StationActionType::StopPairing), static_cast<int>(a[0].type));
  TEST_ASSERT_EQUAL(static_cast<int>(StationUi::Page::Home), static_cast<int>(ui.page()));
}

static void test_camera_list_identify_and_unpair() {
  StationUi ui;
  const StationView v = view();
  ui.onTurn(1, v, 0);  // Home -> camera list
  Screen s = ui.screen(v, 0);
  TEST_ASSERT_EQUAL_STRING("Kameras (2)", s.title.c_str());
  TEST_ASSERT_EQUAL(3, s.lines.size());
  TEST_ASSERT_EQUAL_STRING(" 1      55%  -70", s.lines[0].c_str());  // sorted by number
  TEST_ASSERT_EQUAL_STRING(" 3 PGM  80%  -61", s.lines[1].c_str());
  ui.onTurn(1, v, 10);
  ui.onClick(v, 20);  // camera 3
  TEST_ASSERT_EQUAL_STRING("Kam 3", ui.screen(v, 20).title.c_str());
  ui.onClick(v, 30);  // identify
  auto a = ui.takeActions();
  TEST_ASSERT_EQUAL(static_cast<int>(StationActionType::Identify), static_cast<int>(a[0].type));
  TEST_ASSERT_TRUE(a[0].mac == kCam3);

  ui.onTurn(1, v, 40);
  ui.onClick(v, 50);  // Entkoppeln -> confirm, "Nein" preselected
  TEST_ASSERT_EQUAL(static_cast<int>(StationUi::Page::ConfirmUnpair), static_cast<int>(ui.page()));
  ui.onClick(v, 60);  // Nein: back on the camera, cursor on Entkoppeln
  TEST_ASSERT_EQUAL(0, ui.takeActions().size());
  ui.onClick(v, 80);  // Entkoppeln
  ui.onTurn(1, v, 90);
  ui.onClick(v, 100);  // Ja
  a = ui.takeActions();
  TEST_ASSERT_EQUAL(1, a.size());
  TEST_ASSERT_EQUAL(static_cast<int>(StationActionType::Unpair), static_cast<int>(a[0].type));
  TEST_ASSERT_TRUE(a[0].mac == kCam3);
}

static void test_menu_brightness_and_channel() {
  StationUi ui;
  const StationView v = view();
  ui.onClick(v, 0);  // menu
  TEST_ASSERT_EQUAL_STRING("Pairing starten", ui.screen(v, 0).lines[0].c_str());
  ui.onTurn(3, v, 10);
  ui.onClick(v, 20);  // Helligkeit alle, starts at what receivers use (102 = 40 %)
  TEST_ASSERT_EQUAL_STRING("40 %", ui.screen(v, 20).value.c_str());
  ui.onTurn(3, v, 30);
  ui.onClick(v, 40);
  auto a = ui.takeActions();
  TEST_ASSERT_EQUAL(static_cast<int>(StationActionType::SetBrightnessAll), static_cast<int>(a[0].type));
  TEST_ASSERT_EQUAL(178, a[0].value);  // 70 %

  ui.onTurn(1, v, 50);
  ui.onClick(v, 60);  // Funkkanal
  TEST_ASSERT_EQUAL_STRING("aktuell", ui.screen(v, 60).hint.c_str());
  ui.onClick(v, 70);  // unchanged: no action
  TEST_ASSERT_EQUAL(0, ui.takeActions().size());
  ui.onClick(v, 80);
  ui.onTurn(5, v, 90);
  ui.onClick(v, 100);
  a = ui.takeActions();
  TEST_ASSERT_EQUAL(static_cast<int>(StationActionType::SetChannel), static_cast<int>(a[0].type));
  TEST_ASSERT_EQUAL(11, a[0].value);
  ui.onClick(v, 120);  // back in the menu on Funkkanal
  ui.onTurn(20, v, 130);  // clamps at 13
  TEST_ASSERT_EQUAL_STRING("13", ui.screen(v, 130).value.c_str());
}

static void test_source_and_address_from_the_panel() {
  StationUi ui;
  StationView v = view();
  v.sourceType = SourceType::Atem;
  v.sourceHost = "192.168.10.240";
  ui.onClick(v, 0);
  ui.onTurn(2, v, 10);
  TEST_ASSERT_EQUAL_STRING("Quelle: ATEM", ui.screen(v, 10).lines[2].c_str());
  ui.onClick(v, 20);
  TEST_ASSERT_EQUAL(0, ui.screen(v, 20).selected);  // current type preselected
  ui.onTurn(2, v, 30);  // vMix
  ui.onClick(v, 40);
  TEST_ASSERT_EQUAL_STRING("[192].168.10.240", ui.screen(v, 40).value.c_str());
  ui.onClick(v, 50);
  ui.onClick(v, 60);
  ui.onTurn(-10, v, 70);  // 10 -> 0
  TEST_ASSERT_EQUAL_STRING("192.168.[0].240", ui.screen(v, 70).value.c_str());
  ui.onTurn(-1, v, 75);  // wraps to 255
  ui.onTurn(3, v, 76);   // 2
  ui.onClick(v, 80);
  ui.onBack(85);  // back to group 3
  ui.onTurn(0, v, 86);
  ui.onClick(v, 87);
  ui.onTurn(-200, v, 90);  // 240 -> 40
  TEST_ASSERT_EQUAL_STRING("Klick = verbinden", ui.screen(v, 90).hint.c_str());
  ui.onClick(v, 100);
  auto a = ui.takeActions();
  TEST_ASSERT_EQUAL(1, a.size());
  TEST_ASSERT_EQUAL(static_cast<int>(StationActionType::SetSource), static_cast<int>(a[0].type));
  TEST_ASSERT_EQUAL(static_cast<int>(SourceType::Vmix), static_cast<int>(a[0].source));
  TEST_ASSERT_EQUAL_STRING("192.168.2.40", a[0].text.c_str());

  // "keine" applies at once.
  ui.onClick(v, 110);
  ui.onTurn(3, v, 120);
  ui.onClick(v, 130);
  a = ui.takeActions();
  TEST_ASSERT_EQUAL(static_cast<int>(SourceType::None), static_cast<int>(a[0].source));
}

static void test_status_led() {
  StationView v = view();
  v.sourceType = SourceType::Atem;
  TEST_ASSERT_EQUAL(255, stationRingLevel(v, 0));    // steady
  TEST_ASSERT_EQUAL(255, stationRingLevel(v, 600));
  v.sourceType = SourceType::None;
  TEST_ASSERT_TRUE(stationRingLevel(v, 0) > 50 && stationRingLevel(v, 0) < 255);
  v.sourceType = SourceType::Atem;
  v.sourceConnected = false;                            // slow blink
  TEST_ASSERT_EQUAL(255, stationRingLevel(v, 0));
  TEST_ASSERT_EQUAL(0, stationRingLevel(v, 600));
  v.sourceConnected = true;
  v.receivers[0].batteryPercent = 10;                   // slow blink too
  TEST_ASSERT_EQUAL(0, stationRingLevel(v, 600));
  v.pairingSeconds = 30;                                // fast blink
  TEST_ASSERT_EQUAL(255, stationRingLevel(v, 0));
  TEST_ASSERT_EQUAL(0, stationRingLevel(v, 300));
  TEST_ASSERT_EQUAL(255, stationRingLevel(v, 600));
  v.radioOk = false;                                    // flicker
  TEST_ASSERT_EQUAL(0, stationRingLevel(v, 130));
}

static void test_parse_ipv4() {
  std::array<int, 4> ip{};
  TEST_ASSERT_TRUE(parseIpv4("10.0.0.255", ip));
  TEST_ASSERT_EQUAL(255, ip[3]);
  TEST_ASSERT_FALSE(parseIpv4("atem.local", ip));
  TEST_ASSERT_FALSE(parseIpv4("1.2.3", ip));
  TEST_ASSERT_FALSE(parseIpv4("1.2.3.256", ip));
  TEST_ASSERT_FALSE(parseIpv4("1.2.3.4.5", ip));
  TEST_ASSERT_FALSE(parseIpv4("", ip));
}

static void test_bank_menu_and_global_numbers() {
  StationUi ui;
  StationView v = view();
  v.bank = 2;
  v.groupSize = 2;
  ui.onClick(v, 0);   // menu
  ui.onTurn(5, v, 10);
  Screen s = ui.screen(v, 10);
  TEST_ASSERT_EQUAL_STRING("Bank 17-32 auto", s.lines[s.selected].c_str());
  ui.onClick(v, 20);  // Bank page, starts at Auto
  TEST_ASSERT_EQUAL_STRING("Auto", ui.screen(v, 20).value.c_str());
  ui.onTurn(3, v, 30);
  TEST_ASSERT_EQUAL_STRING("Kam 33-48", ui.screen(v, 30).value.c_str());
  ui.onClick(v, 40);
  auto actions = ui.takeActions();
  TEST_ASSERT_EQUAL(1, actions.size());
  TEST_ASSERT_EQUAL(static_cast<int>(StationActionType::SetBank), static_cast<int>(actions[0].type));
  TEST_ASSERT_EQUAL(3, actions[0].value);

  // Camera numbers and the home title follow the bank.
  ui.onBack(50);
  ui.onBack(60);
  TEST_ASSERT_NOT_EQUAL(std::string::npos, ui.screen(v, 60).title.find("B2"));
  StationReceiver r;
  r.id = 3;
  r.online = true;
  r.batteryPercent = 80;
  TEST_ASSERT_EQUAL_STRING("19 PGM  80%    0", cameraLine(r, TallyState::Program, 2).c_str());
  v.bankConflict = true;
  TEST_ASSERT_EQUAL_STRING("Bank 2 doppelt!", ui.screen(v, 60).footer.c_str());
}

static void test_back_and_idle_return_home() {
  StationUi ui;
  const StationView v = view();
  ui.onClick(v, 0);
  ui.onTurn(6, v, 10);
  ui.onClick(v, 20);  // Info
  TEST_ASSERT_EQUAL_STRING("Netz  4321  Kanal 6", ui.screen(v, 20).lines[2].c_str());
  ui.onBack(30);
  TEST_ASSERT_EQUAL(static_cast<int>(StationUi::Page::Menu), static_cast<int>(ui.page()));
  ui.poll(v, 30 + StationUi::kIdleMs - 1);
  TEST_ASSERT_EQUAL(static_cast<int>(StationUi::Page::Menu), static_cast<int>(ui.page()));
  ui.poll(v, 30 + StationUi::kIdleMs);
  TEST_ASSERT_EQUAL(static_cast<int>(StationUi::Page::Home), static_cast<int>(ui.page()));
}

static void test_quadrature_counts_detents_and_ignores_bounce() {
  QuadratureDecoder q(4);
  q.reset(true, true);
  // One detent one way: 11 -> 01 -> 00 -> 10 -> 11
  TEST_ASSERT_EQUAL(0, q.update(false, true));
  TEST_ASSERT_EQUAL(0, q.update(false, false));
  TEST_ASSERT_EQUAL(0, q.update(true, false));
  const int first = q.update(true, true);
  TEST_ASSERT_TRUE(first == 1 || first == -1);
  // Bounce on one contact goes back and forth: no step.
  TEST_ASSERT_EQUAL(0, q.update(false, true));
  TEST_ASSERT_EQUAL(0, q.update(true, true));
  TEST_ASSERT_EQUAL(0, q.update(false, true));
  TEST_ASSERT_EQUAL(0, q.update(true, true));
  // The other way round gives the opposite sign.
  TEST_ASSERT_EQUAL(0, q.update(true, false));
  TEST_ASSERT_EQUAL(0, q.update(false, false));
  TEST_ASSERT_EQUAL(0, q.update(false, true));
  TEST_ASSERT_EQUAL(-first, q.update(true, true));
}

static std::uint32_t counter = 0;
static std::uint32_t fakeRandom() { return 0x9E3779B9u * ++counter; }

static void test_create_network_and_config_roundtrip() {
  BridgeConfig c = BridgeConfig::defaults();
  TEST_ASSERT_TRUE(needsNetwork(c));
  createNetwork(c, fakeRandom, 11);
  TEST_ASSERT_FALSE(needsNetwork(c));
  TEST_ASSERT_NOT_EQUAL(0, c.networkId);
  TEST_ASSERT_EQUAL(11, c.channel);
  TEST_ASSERT_EQUAL_STRING("", applyConfigLine(c, "name Regie links 2").c_str());
  TEST_ASSERT_EQUAL_STRING("Regie links", c.name.c_str());  // cut to 12, trimmed

  BridgeConfig back = BridgeConfig::defaults();
  TEST_ASSERT_EQUAL(0, applyConfigText(back, serializeConfig(c)));
  TEST_ASSERT_TRUE(back.key == c.key);
  TEST_ASSERT_EQUAL(c.networkId, back.networkId);
  TEST_ASSERT_EQUAL_STRING(c.name.c_str(), back.name.c_str());

  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "key 00000000000000000000000000000000").size());
  TEST_ASSERT_NOT_EQUAL(0, applyConfigLine(c, "key 1234").size());
}

static void test_pick_quiet_channel() {
  TEST_ASSERT_EQUAL(1, pickQuietChannel(nullptr, nullptr, 0));
  // Busy on 1 and 6: 11 wins.
  const std::uint8_t ch[] = {1, 1, 6, 5};
  const std::int8_t rssi[] = {-40, -60, -50, -70};
  TEST_ASSERT_EQUAL(11, pickQuietChannel(ch, rssi, 4));
  // Strong network on 11 and a weak one on 1: 1 wins over 6 (6 overlaps 9).
  const std::uint8_t ch2[] = {11, 9, 1};
  const std::int8_t rssi2[] = {-35, -50, -90};
  TEST_ASSERT_EQUAL(1, pickQuietChannel(ch2, rssi2, 3));
}

static void test_power_key_standby_and_wake() {
  PowerKey k;
  using E = PowerKey::Event;
  TEST_ASSERT_TRUE(k.update(true, 1000) == E::None);
  TEST_ASSERT_TRUE(k.update(true, 2000) == E::None);
  TEST_ASSERT_TRUE(k.update(false, 2100) == E::Home);  // short press
  TEST_ASSERT_FALSE(k.standby());

  TEST_ASSERT_TRUE(k.update(true, 5000) == E::None);
  TEST_ASSERT_TRUE(k.update(true, 6999) == E::None);
  TEST_ASSERT_TRUE(k.update(true, 7000) == E::EnterStandby);  // while held
  TEST_ASSERT_TRUE(k.standby());
  TEST_ASSERT_TRUE(k.update(true, 9000) == E::None);          // fires once
  TEST_ASSERT_TRUE(k.update(false, 9100) == E::None);         // no Home on release

  TEST_ASSERT_TRUE(k.update(true, 20000) == E::Wake);
  TEST_ASSERT_FALSE(k.standby());
  TEST_ASSERT_TRUE(k.update(true, 23000) == E::None);  // same press: no standby again
  TEST_ASSERT_TRUE(k.update(false, 23100) == E::None);

  StationView v;
  v.radioOk = true;
  v.sourceConnected = true;
  v.sourceType = SourceType::Atem;
  v.standby = true;
  const std::uint8_t glow = stationRingLevel(v, 0);
  TEST_ASSERT_TRUE(glow > 0 && glow < 40);

  StationUi ui;
  ui.onClick(v, 0);  // menu
  TEST_ASSERT_TRUE(ui.page() == StationUi::Page::Menu);
  ui.onHomeKey(10);
  TEST_ASSERT_TRUE(ui.page() == StationUi::Page::Home);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_home_shows_source_and_name);
  RUN_TEST(test_home_footer_warns_by_priority);
  RUN_TEST(test_pair_button_toggles_pairing);
  RUN_TEST(test_camera_list_identify_and_unpair);
  RUN_TEST(test_menu_brightness_and_channel);
  RUN_TEST(test_source_and_address_from_the_panel);
  RUN_TEST(test_parse_ipv4);
  RUN_TEST(test_status_led);
  RUN_TEST(test_bank_menu_and_global_numbers);
  RUN_TEST(test_back_and_idle_return_home);
  RUN_TEST(test_quadrature_counts_detents_and_ignores_bounce);
  RUN_TEST(test_create_network_and_config_roundtrip);
  RUN_TEST(test_pick_quiet_channel);
  RUN_TEST(test_power_key_standby_and_wake);
  return UNITY_END();
}
