// Tally receiver firmware (Seeed XIAO ESP32-S3).
//
// Listens for tally frames over ESP-NOW (from a station) or, in Wi-Fi mode,
// over UDP in a normal Wi-Fi network (from the PC hub), and shows the state of its own
// number on the front ring (audience) and the back LED and display (camera
// operator). Reports battery and signal to the bridge every 2 s.
//
// Button (acts on release; while held, the display says what a release does
// and the back LED shows it: white number, red off, blue pairing):
//   short press        front brightness (while choosing: count up)
//   hold 1.5 s         choose the number 1..16 (while choosing: save)
//   hold 3 s           switch off (deep sleep); hold 1 s to switch on again
//   hold 5 s           pair with a station: search all channels for a
//                      station whose pairing window is open
//   hold 8 s or more   nothing
// The number can also be set from the bridge's web page.
// Serial console (115200): id <n> | network <n> | key <32 hex> | pair | unpair | off |
//   preview on|off | power battery|pack | packtime <minutes> | info |
//   mode espnow|wifi | wifi ssid|pass|ip|power ... | wifi scan | hub <ip>|auto | restart
//   (see wifi_settings.h; the hub's setup page sends the same lines)
//
// Power: variant A runs from a LiPo cell; variant B ("power pack") from a
// USB-C AA pack with a supercap that bridges a pack swap (docs/receiver-usb.md).
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

#include <tally_core.h>

#include <cstdio>
#include <memory>
#include <string>

#include "../common/espnow_link.h"
#include "pins.h"
#include "receiver_settings.h"
#include "wifi_link.h"

namespace {

Adafruit_NeoPixel front(hw::kFrontLedCount, pins::kFrontLeds, NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel back(hw::kBackLedCount, pins::kBackLeds, NEO_GRB + NEO_KHZ800);
U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R2, U8X8_PIN_NONE, pins::kScl, pins::kSda);

receiver_settings::Stored stored;
std::unique_ptr<tally::ReceiverController> controller;
std::unique_ptr<tally::ChannelScanner> scanner;
std::uint32_t lastFrameMs = 0;
bool everReceived = false;
std::string consoleLine;

// Wi-Fi mode (stored.settings.link == Wifi): fixed at start, a change restarts.
bool wifiMode = false;
std::uint32_t hubIp = 0;  // learned from signed tally frames, else configured
std::uint16_t hubPort = tally::kHubPort;
bool powerSaving = false;

tally::MacAddress ownMac() { return wifiMode ? wifi_link::ownMac() : espnow_link::ownMac(); }

void showLeds(std::uint32_t now) {
  const tally::IndicatorOutput out = controller->leds(now);
  static tally::Rgb lastFront{1, 1, 1}, lastBack{1, 1, 1};
  static std::uint8_t lastBrightness = 0;
  const std::uint8_t brightness = controller->frontBrightness();
  if (out.front != lastFront || brightness != lastBrightness) {
    front.setBrightness(brightness);
    front.fill(front.Color(out.front.r, out.front.g, out.front.b));
    front.show();
    lastFront = out.front;
    lastBrightness = brightness;
  }
  if (out.back != lastBack) {
    back.setBrightness(hw::kBackBrightness);
    back.fill(back.Color(out.back.r, out.back.g, out.back.b));
    back.show();
    lastBack = out.back;
  }
}

// Full screen while pairing: what the receiver is doing and with whom.
void drawPairing(const tally::DisplayModel& d) {
  display.clearBuffer();
  display.setFont(u8g2_font_7x14B_tf);
  char line[32];
  switch (d.pairState) {
    case tally::PairingClient::State::Searching:
      display.drawStr(0, 14, "PAIRING");
      display.setFont(u8g2_font_6x10_tf);
      display.drawStr(0, 32, "Suche Station ...");
      display.drawStr(0, 44, "Station: Pair-Knopf");
      std::snprintf(line, sizeof line, "noch %lus", static_cast<unsigned long>(d.pairSecondsLeft));
      display.drawStr(0, 63, line);
      break;
    case tally::PairingClient::State::Joining:
      display.drawStr(0, 14, "PAIRING");
      display.setFont(u8g2_font_6x10_tf);
      display.drawStr(0, 32, "Verbinde mit");
      display.drawStr(0, 44, d.stationName[0] ? d.stationName : "Station");
      break;
    case tally::PairingClient::State::Paired:
      display.drawStr(0, 14, "GEKOPPELT");
      display.setFont(u8g2_font_6x10_tf);
      display.drawStr(0, 32, d.stationName[0] ? d.stationName : "Station");
      break;
    case tally::PairingClient::State::Failed:
    case tally::PairingClient::State::Idle:
      display.drawStr(0, 14, "KEINE STATION");
      display.setFont(u8g2_font_6x10_tf);
      display.drawStr(0, 32, "Pair-Knopf an der");
      display.drawStr(0, 44, "Station druecken,");
      display.drawStr(0, 56, "dann 5 s halten");
      break;
  }
  display.sendBuffer();
}

const char* holdText(tally::HoldAction a) {
  switch (a) {
    case tally::HoldAction::Number: return "NUMMER";
    case tally::HoldAction::Save: return "SPEICHERN";
    case tally::HoldAction::PowerOff: return "AUS";
    case tally::HoldAction::Pair: return "PAIRING";
    case tally::HoldAction::Cancel: return "NICHTS";
    case tally::HoldAction::None: break;
  }
  return "NICHTS";
}

// Full screen while the button is held: what letting go does now, and what
// comes next if it is held longer.
void drawHold(const tally::DisplayModel& d) {
  display.clearBuffer();
  display.setFont(u8g2_font_6x10_tf);
  display.drawStr(0, 10, "Loslassen =");
  display.setFont(u8g2_font_10x20_tf);
  display.drawStr(0, 32, holdText(d.hold));
  if (d.holdNext != tally::HoldAction::None) {
    display.drawFrame(0, 40, 128, 9);
    display.drawBox(2, 42, (124 * d.holdProgress) / 100, 5);
    display.setFont(u8g2_font_6x10_tf);
    char line[32];
    std::snprintf(line, sizeof line, "weiter halten: %s", holdText(d.holdNext));
    display.drawStr(0, 62, line);
  }
  display.sendBuffer();
}

void showDisplay(std::uint32_t now) {
  static std::uint32_t lastDraw = 0;
  if (now - lastDraw < 100) return;  // 10 fps is plenty
  lastDraw = now;
  const tally::DisplayModel d = controller->display(now);
  if (d.holding) {
    drawHold(d);
    return;
  }

  display.clearBuffer();
  char num[4] = "--";
  if (tally::isValidReceiverId(d.id)) std::snprintf(num, sizeof num, "%u", tally::cameraNumber(d.bank, d.id));
  if (!d.idBlink) {
    display.setFont(u8g2_font_logisoso42_tn);
    display.drawStr(0, 46, num);
  }
  display.setFont(u8g2_font_7x14B_tf);
  const char* state = "";
  switch (d.mode) {
    case tally::DisplayModel::Mode::SelectId: state = "NUMMER?"; break;
    case tally::DisplayModel::Mode::NoSignal:
      state = !wifiMode ? "KEIN FUNK" : wifi_link::connected() ? "KEIN HUB" : "KEIN WLAN";
      break;
    case tally::DisplayModel::Mode::Unpaired: state = "KOPPELN"; break;
    case tally::DisplayModel::Mode::Pairing:
    case tally::DisplayModel::Mode::PairResult:
      drawPairing(d);
      return;
    case tally::DisplayModel::Mode::Normal:
      state = !d.sourceConnected                       ? "MISCHER?"
              : d.state == tally::TallyState::Program ? "PGM"
              : d.state == tally::TallyState::Preview ? "PVW"
                                                      : "";
      break;
  }
  display.drawStr(64, 28, state);

  // Bottom line: battery and signal.
  display.setFont(u8g2_font_6x10_tf);
  char line[32];
  if (d.powerMode == tally::PowerMode::UsbPack) {
    if (d.onBuffer) {
      // Blink so the operator notices; seconds until LEDs off (or sleep).
      if ((now / 500) % 2 == 0) {
        std::snprintf(line, sizeof line, d.ledsOff ? "LED AUS %us" : "PUFFER %us", d.bufferSeconds);
      } else {
        std::snprintf(line, sizeof line, "PACK EIN!");
      }
    } else {
      std::snprintf(line, sizeof line, "Pack %lu:%02lu%s",
                    static_cast<unsigned long>(d.packMinutesUsed / 60),
                    static_cast<unsigned long>(d.packMinutesUsed % 60), d.packLow ? " TAUSCH" : "");
    }
  } else if (d.batteryPercent == 255) {
    std::snprintf(line, sizeof line, "Akku ?");
  } else {
    std::snprintf(line, sizeof line, "Akku %u%%%s", d.batteryPercent, d.usbPower ? " USB" : "");
  }
  display.drawStr(0, 63, line);
  if (d.mode != tally::DisplayModel::Mode::NoSignal && !d.onBuffer) {
    std::snprintf(line, sizeof line, "%d dBm", d.rssi);
    display.drawStr(80, 63, line);
  }
  display.sendBuffer();
}

std::uint16_t readMillivolts(int pin, float divider) {
  std::uint32_t sum = 0;
  for (int i = 0; i < 16; ++i) sum += analogReadMilliVolts(pin);
  return static_cast<std::uint16_t>(sum / 16 * divider);
}

bool packMode() { return stored.settings.powerMode == tally::PowerMode::UsbPack; }

// Variant B: buffer nearly empty. Everything dark, wake every 2 s to check
// whether a pack is back (setup() then decides whether to stay asleep).
void deepSleep() {
  front.clear();
  front.show();
  back.clear();
  back.show();
  display.setPowerSave(1);
  digitalWrite(pins::kLedPower, LOW);
  esp_sleep_enable_timer_wakeup(2ULL * 1000 * 1000);
  esp_deep_sleep_start();
}

void saveSettings();

// Deep sleep until the button is pressed (setup() then wants it held for
// kPowerOnHoldMs). Variant A draws a few hundred microamps like this,
// mostly the boost module; for storage, unplug the cell.
[[noreturn]] void sleepUntilButton() {
  digitalWrite(pins::kLedPower, LOW);
  const gpio_num_t ledPower = static_cast<gpio_num_t>(pins::kLedPower);
  rtc_gpio_init(ledPower);
  rtc_gpio_set_direction(ledPower, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pullup_dis(ledPower);
  rtc_gpio_pulldown_en(ledPower);  // LED supply stays off while asleep
  const gpio_num_t button = static_cast<gpio_num_t>(pins::kButton);
  rtc_gpio_pullup_en(button);
  rtc_gpio_pulldown_dis(button);
  esp_sleep_enable_ext0_wakeup(button, 0);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // keeps the pulls
  esp_deep_sleep_start();
  for (;;) {
  }
}

void powerOff() {
  if (controller->takeSettingsChanged()) saveSettings();
  display.clearBuffer();
  display.setFont(u8g2_font_10x20_tf);
  display.drawStr(0, 32, "AUS");
  display.sendBuffer();
  front.clear();
  front.show();
  back.clear();
  back.show();
  delay(800);
  display.setPowerSave(1);
  sleepUntilButton();
}

// After a wake by the button: on only if it is held for kPowerOnHoldMs, so a
// knock in the bag does not switch the tally on. Returns once released.
void confirmPowerOn() {
  const std::uint32_t start = millis();
  while (digitalRead(pins::kButton) == LOW && millis() - start < hw::kPowerOnHoldMs) delay(10);
  if (millis() - start < hw::kPowerOnHoldMs) sleepUntilButton();
}

void waitForRelease() {
  display.clearBuffer();
  display.setFont(u8g2_font_10x20_tf);
  display.drawStr(0, 32, "EIN");
  display.sendBuffer();
  back.setBrightness(hw::kBackBrightness);
  back.fill(back.Color(0, 255, 0));
  back.show();
  while (digitalRead(pins::kButton) == LOW) delay(10);
  back.clear();
  back.show();
  delay(50);  // let the contact settle
}

void readBattery(std::uint32_t now) {
  static std::uint32_t last = 0;
  // On the buffer every 250 ms, so the LEDs go dark before they misbehave.
  const std::uint32_t interval = packMode() && controller->packPower().onBuffer() ? 250 : 1000;
  if (now - last < interval && last != 0) return;
  last = now;
  if (packMode()) {
    controller->setPackPower(readMillivolts(pins::kUsbSenseAdc, hw::kUsbSenseDivider),
                             readMillivolts(pins::kBatteryAdc, hw::kBatteryDivider), now);
    if (controller->shouldSleep()) deepSleep();
    return;
  }
  const std::uint16_t mv = readMillivolts(pins::kBatteryAdc, hw::kBatteryDivider);
  // Without a dedicated sense pin, a fully charged cell under the charger
  // is the best hint for external power.
  controller->setBattery(mv, mv >= hw::kChargingMillivolts);
}

void saveSettings() {
  stored.settings = controller->settings();
  receiver_settings::save(stored);
}

void handleConsole(const std::string& line) {
  unsigned value = 0;
  char word[16] = {0}, arg[8] = {0};
  std::sscanf(line.c_str(), "%15s %7s", word, arg);
  const std::string cmd = word;
  if (line == "wifi scan") {
    wifi_link::printScan();
    return;
  }
  {
    tally::ReceiverSettings s = controller->settings();
    tally::WifiSettings w = stored.wifi;
    const tally::WifiCommandResult r = tally::applyWifiCommand(line, w, s);
    if (r.recognized) {
      if (!r.error.empty()) {
        Serial.printf("error: %s\n", r.error.c_str());
        return;
      }
      if (!controller->flashWritesAllowed()) {
        Serial.println("on buffer: plug in a pack first");
        return;
      }
      stored.settings = s;
      stored.wifi = w;
      receiver_settings::save(stored);
      if (r.restartNeeded) {
        Serial.println("saved, restarting");
        Serial.flush();
        delay(100);
        ESP.restart();
      }
      controller.reset(new tally::ReceiverController(s, ownMac()));
      Serial.println(r.applyOnRestart ? "saved, applies after restart" : "saved");
      return;
    }
  }
  if (line == "restart") {
    Serial.println("restarting");
    Serial.flush();
    delay(100);
    ESP.restart();
  }
  if (cmd == "info") {
    const tally::MacAddress mac = ownMac();
    Serial.printf("tally receiver %u.%u, mac %02X:%02X:%02X:%02X:%02X:%02X\n",
                  tally::kFirmwareMajor, tally::kFirmwareMinor, mac[0], mac[1], mac[2], mac[3],
                  mac[4], mac[5]);
    Serial.printf("id %u, network %u%s, brightness %u, front preview %s\n",
                  controller->settings().id, controller->settings().networkId,
                  controller->paired() ? "" : " (not paired)", controller->settings().brightness,
                  controller->settings().frontShowsPreview ? "on" : "off");
    Serial.print(tally::describeWifi(stored.wifi, controller->settings()).c_str());
    if (wifiMode) {
      Serial.printf("wifi: %s, ip %s, %d dBm, hub %s, radio %s\n",
                    wifi_link::connected() ? "connected" : "NOT CONNECTED",
                    tally::ipToString(wifi_link::localIp()).c_str(), wifi_link::rssi(),
                    hubIp ? tally::ipToString(hubIp).c_str() : "not found yet",
                    powerSaving ? "modem sleep" : "always on");
    } else {
      Serial.printf("esp-now channel %u%s\n", scanner->channel(),
                    scanner->searching() ? " (searching)" : "");
    }
    if (packMode()) {
      const tally::PackPowerMonitor& p = controller->packPower();
      Serial.printf("power: pack (runtime %u min), %s, supercap %u mV, pack in for %lu min\n",
                    controller->settings().packMinutes, p.onBuffer() ? "ON BUFFER" : "usb ok",
                    p.capMillivolts(), static_cast<unsigned long>(p.packAgeMs(millis()) / 60000));
    } else {
      Serial.println("power: battery");
    }
    Serial.printf("frames %lu, lost %lu, queue drops %lu\n",
                  static_cast<unsigned long>(controller->link().receivedFrames()),
                  static_cast<unsigned long>(controller->link().lostFrames()),
                  static_cast<unsigned long>(espnow_link::droppedPackets()));
    return;
  }
  if (cmd == "off") {
    Serial.println("off: hold the button 1 s to switch on");
    Serial.flush();
    powerOff();
  }
  if (cmd == "pair") {
    controller->startPairing(millis());
    Serial.println("pairing: press the pair button on the station");
    return;
  }
  tally::ReceiverSettings s = controller->settings();
  char keyArg[40] = {0};
  if (cmd == "unpair") {
    s.networkId = tally::kPairingNetwork;
    s.key = tally::NetworkKey{};
  } else if (cmd == "key" && std::sscanf(line.c_str(), "%*s %39s", keyArg) == 1 &&
             tally::keyFromHex(keyArg, s.key)) {
    // key set
  } else if (cmd == "id" && std::sscanf(arg, "%u", &value) == 1 && value <= tally::kMaxReceivers) {
    s.id = static_cast<tally::ReceiverId>(value);
  } else if (cmd == "network" && std::sscanf(arg, "%u", &value) == 1 && value >= 1 && value <= 65535) {
    s.networkId = static_cast<std::uint16_t>(value);
  } else if (cmd == "preview" && (std::string(arg) == "on" || std::string(arg) == "off")) {
    s.frontShowsPreview = std::string(arg) == "on";
  } else if (cmd == "power" && (std::string(arg) == "battery" || std::string(arg) == "pack")) {
    s.powerMode = std::string(arg) == "pack" ? tally::PowerMode::UsbPack : tally::PowerMode::Battery;
  } else if (cmd == "packtime" && std::sscanf(arg, "%u", &value) == 1 && value >= 30 && value <= 2400) {
    s.packMinutes = static_cast<std::uint16_t>(value);
  } else {
    Serial.println(
        "commands: info | pair | unpair | off | id <0-16> | network <1-65535> | key <32 hex> |\n"
        "  preview on|off | power battery|pack | packtime <30-2400 minutes> |\n"
        "  mode espnow|wifi | wifi ssid <name> | wifi pass <password> | wifi scan |\n"
        "  wifi ip dhcp | wifi ip <address> <mask> <gateway> | wifi power adaptive|full|save |\n"
        "  hub <address> [port] | hub auto | restart");
    return;
  }
  if (!controller->flashWritesAllowed()) {
    Serial.println("on buffer: plug in a pack first");
    return;
  }
  stored.settings = s;
  receiver_settings::save(stored);
  // Recreate the controller with the new settings; link state restarts.
  controller.reset(new tally::ReceiverController(s, ownMac()));
  Serial.println("saved");
}

void pollConsole() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (!consoleLine.empty()) handleConsole(consoleLine);
      consoleLine.clear();
    } else if (consoleLine.size() < 128) {
      consoleLine += c;
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  const bool wokenByButton = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0;
  if (wokenByButton) {
    rtc_gpio_deinit(static_cast<gpio_num_t>(pins::kButton));
    rtc_gpio_deinit(static_cast<gpio_num_t>(pins::kLedPower));
  }
  pinMode(pins::kButton, INPUT_PULLUP);
  if (wokenByButton) confirmPowerOn();
  pinMode(pins::kLedPower, OUTPUT);
  digitalWrite(pins::kLedPower, HIGH);
  delay(5);  // LED supply up before the first data bit
  analogSetPinAttenuation(pins::kBatteryAdc, ADC_11db);
  analogSetPinAttenuation(pins::kUsbSenseAdc, ADC_11db);
  stored = receiver_settings::load();
  if (packMode()) {
    // Woken from deep sleep with the buffer still empty and no pack: sleep on.
    tally::PackPowerMonitor p;
    p.update(readMillivolts(pins::kUsbSenseAdc, hw::kUsbSenseDivider),
             readMillivolts(pins::kBatteryAdc, hw::kBatteryDivider), 0);
    if (p.shouldSleep()) {
      esp_sleep_enable_timer_wakeup(2ULL * 1000 * 1000);
      esp_deep_sleep_start();
    }
  }

  front.begin();
  back.begin();
  front.clear();
  front.show();
  back.clear();
  back.show();
  display.begin();
  if (wokenByButton) waitForRelease();

  wifiMode = stored.settings.link == tally::LinkMode::Wifi;
  if (wifiMode) {
    hubIp = stored.wifi.hubIp;
    hubPort = stored.wifi.hubPort;
    wifi_link::begin(stored.wifi);
  } else if (!espnow_link::begin(stored.channel)) {
    Serial.println("ERROR: ESP-NOW radio failed to start");
  }
  controller.reset(new tally::ReceiverController(stored.settings, ownMac()));
  scanner.reset(new tally::ChannelScanner(stored.channel));
  Serial.printf("tally receiver %u.%u, id %u, mode %s\n", tally::kFirmwareMajor,
                tally::kFirmwareMinor, stored.settings.id, wifiMode ? "wifi" : "espnow");
}

namespace {

// Wi-Fi mode: frames come from the hub over UDP; no channels to search.
void loopWifi(std::uint32_t now) {
  wifi_link::poll(now);
  wifi_link::Datagram d;
  while (wifi_link::receive(d)) {
    const std::uint32_t before = controller->link().receivedFrames();
    controller->onRadioFrame(d.data, d.len, wifi_link::rssi(), now);
    if (controller->link().receivedFrames() != before) {
      // A frame signed with our key: this is our hub, answer there.
      lastFrameMs = now;
      everReceived = true;
      hubIp = d.fromIp;
      hubPort = d.fromPort;
    }
  }
  controller->poll(now);
  controller->takePairedChannel();  // no radio channel to follow in Wi-Fi mode

  controller->onButton(digitalRead(pins::kButton) == LOW, now);
  if (controller->takePowerOffRequest()) powerOff();
  if (controller->takeSettingsChanged()) saveSettings();

  readBattery(now);
  std::uint8_t buf[tally::kMaxFrameSize];
  const std::size_t n = controller->pollStatus(now, buf, sizeof buf);
  if (n > 0) {
    // Pair requests go to everyone. Status goes to the hub, and as a
    // broadcast too while the hub is unknown or silent, so a restarted hub
    // (or one with a new address) finds us again.
    const bool hubQuiet = !everReceived || now - lastFrameMs > 5000;
    if (!controller->pairingActive() && hubIp != 0) wifi_link::sendTo(hubIp, hubPort, buf, n);
    if (controller->pairingActive() || hubIp == 0 || hubQuiet) {
      wifi_link::broadcast(tally::kHubPort, buf, n);
    }
  }

  // Modem sleep saves about 60 mA but delays a frame up to one beacon
  // interval; adaptive keeps the radio on while it matters.
  bool save = false;
  switch (stored.wifi.power) {
    case tally::WifiPower::Full: save = false; break;
    case tally::WifiPower::Save: save = true; break;
    case tally::WifiPower::Adaptive: save = !controller->wantsFullRadio(now); break;
  }
  if (save != powerSaving) {
    powerSaving = save;
    wifi_link::setPowerSave(save);
  }
}

}  // namespace

void loop() {
  const std::uint32_t now = millis();
  if (wifiMode) {
    loopWifi(now);
    showLeds(now);
    showDisplay(now);
    pollConsole();
    delay(1);
    return;
  }

  RadioPacket packet;
  while (espnow_link::receive(packet)) {
    // Only frames that pass the network and signature checks count as
    // "station heard" for the channel search.
    const std::uint32_t before = controller->link().receivedFrames();
    controller->onRadioFrame(packet.data, packet.len, packet.rssi, now);
    const bool tallyFrame = controller->link().receivedFrames() != before;
    if (tallyFrame) {
      lastFrameMs = now;
      everReceived = true;
    }
  }

  controller->poll(now);
  static std::uint8_t pairingRadioChannel = 0;
  const std::uint8_t pairCh = controller->pairingChannel(now);
  if (pairCh != 0) {
    // Pairing: the controller sweeps the channels, the scanner waits.
    if (pairCh != pairingRadioChannel) {
      espnow_link::setChannel(pairCh);
      pairingRadioChannel = pairCh;
    }
  } else if (pairingRadioChannel != 0) {
    // Pairing ended: back to the stored or the newly paired channel.
    pairingRadioChannel = 0;
    const std::uint8_t paired = controller->takePairedChannel();
    if (paired != 0) stored.channel = paired;
    scanner.reset(new tally::ChannelScanner(stored.channel));
    espnow_link::setChannel(stored.channel);
    everReceived = false;
  } else if (scanner->poll(now, lastFrameMs, everReceived)) {
    espnow_link::setChannel(scanner->channel());
  } else if (!scanner->searching() && everReceived && scanner->channel() != stored.channel &&
             now - lastFrameMs < 200 && controller->flashWritesAllowed()) {
    stored.channel = scanner->channel();  // remember the channel that works
    saveSettings();
  }

  controller->onButton(digitalRead(pins::kButton) == LOW, now);
  if (controller->takePowerOffRequest()) powerOff();
  if (controller->takeSettingsChanged()) saveSettings();

  readBattery(now);
  std::uint8_t buf[tally::kMaxFrameSize];
  const std::size_t n = controller->pollStatus(now, buf, sizeof buf);
  if (n > 0 && (controller->pairingActive() || !scanner->searching())) {
    espnow_link::broadcast(buf, n);
  }

  showLeds(now);
  showDisplay(now);
  pollConsole();
  delay(1);
}
