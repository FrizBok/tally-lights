// Tally receiver firmware (Seeed XIAO ESP32-S3).
//
// Listens for tally frames over ESP-NOW and shows the state of its own
// number on the front ring (audience) and the back LED and display (camera
// operator). Reports battery and signal to the bridge every 2 s.
//
// Number: 16-position rotary switch, position 0..F = number 1..16. Turning it
// sets the number; a number given from the bridge stays until it is turned.
// Button: short press cycles the front brightness; hold 1.5 s to choose the
// number (short presses count up, hold again to save), e.g. without the dial.
// Hold 5 s to pair with a station: the receiver searches all channels for a
// station whose pairing window is open and joins the strongest one.
// Serial console (115200): id <n> | network <n> | key <32 hex> | pair | unpair |
//   preview on|off | power battery|pack | packtime <minutes> | dial on|off | info
//
// Power: variant A runs from an 18650 cell; variant B ("power pack") from a
// USB-C AA pack with a supercap that bridges a pack swap (docs/receiver-usb.md).
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <esp_sleep.h>

#include <tally_core.h>

#include <cstdio>
#include <memory>
#include <string>

#include "../common/espnow_link.h"
#include "pins.h"
#include "receiver_settings.h"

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

void showDisplay(std::uint32_t now) {
  static std::uint32_t lastDraw = 0;
  if (now - lastDraw < 100) return;  // 10 fps is plenty
  lastDraw = now;
  const tally::DisplayModel d = controller->display(now);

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
    case tally::DisplayModel::Mode::NoSignal: state = "KEIN FUNK"; break;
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
  if (d.dialDiffers && d.mode != tally::DisplayModel::Mode::SelectId) {
    // Number came from the bridge; show what the switch would give.
    display.setFont(u8g2_font_6x10_tf);
    char sw[12];
    std::snprintf(sw, sizeof sw, "auf %u", tally::cameraNumber(d.bank, d.dialNumber));
    display.drawStr(64, 40, "Schalter");
    display.drawStr(64, 51, sw);
  }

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

std::uint8_t readDial() {
  std::uint8_t code = 0;
  for (int i = 0; i < 4; ++i) {
    if (digitalRead(pins::kDialBits[i]) == LOW) code |= static_cast<std::uint8_t>(1u << i);
  }
  return code;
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
  esp_sleep_enable_timer_wakeup(2ULL * 1000 * 1000);
  esp_deep_sleep_start();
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
  if (cmd == "info") {
    const tally::MacAddress mac = espnow_link::ownMac();
    Serial.printf("tally receiver %u.%u, mac %02X:%02X:%02X:%02X:%02X:%02X\n",
                  tally::kFirmwareMajor, tally::kFirmwareMinor, mac[0], mac[1], mac[2], mac[3],
                  mac[4], mac[5]);
    Serial.printf("id %u, network %u%s, channel %u%s, brightness %u, front preview %s\n",
                  controller->settings().id, controller->settings().networkId,
                  controller->paired() ? "" : " (not paired)", scanner->channel(),
                  scanner->searching() ? " (searching)" : "", controller->settings().brightness,
                  controller->settings().frontShowsPreview ? "on" : "off");
    if (packMode()) {
      const tally::PackPowerMonitor& p = controller->packPower();
      Serial.printf("power: pack (runtime %u min), %s, supercap %u mV, pack in for %lu min\n",
                    controller->settings().packMinutes, p.onBuffer() ? "ON BUFFER" : "usb ok",
                    p.capMillivolts(), static_cast<unsigned long>(p.packAgeMs(millis()) / 60000));
    } else {
      Serial.println("power: battery");
    }
    if (controller->settings().dialEnabled) {
      const std::uint8_t pos = controller->dialPosition();
      if (pos <= 15) {
        Serial.printf("dial: position %X = number %u\n", pos, pos + 1);
      } else {
        Serial.println("dial: reading");
      }
    } else {
      Serial.println("dial: off");
    }
    Serial.printf("frames %lu, lost %lu, queue drops %lu\n",
                  static_cast<unsigned long>(controller->link().receivedFrames()),
                  static_cast<unsigned long>(controller->link().lostFrames()),
                  static_cast<unsigned long>(espnow_link::droppedPackets()));
    return;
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
  } else if (cmd == "dial" && (std::string(arg) == "on" || std::string(arg) == "off")) {
    s.dialEnabled = std::string(arg) == "on";
    // Turning it on takes the switch position on the next read.
    s.dialPosition = tally::ReceiverSettings::kNoDialPosition;
  } else {
    Serial.println(
        "commands: info | pair | unpair | id <0-16> | network <1-65535> | key <32 hex> |\n"
        "  preview on|off | power battery|pack | packtime <30-2400 minutes> | dial on|off");
    return;
  }
  if (!controller->flashWritesAllowed()) {
    Serial.println("on buffer: plug in a pack first");
    return;
  }
  stored.settings = s;
  receiver_settings::save(stored);
  // Recreate the controller with the new settings; link state restarts.
  controller.reset(new tally::ReceiverController(s, espnow_link::ownMac()));
  Serial.println("saved");
}

void pollConsole() {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') {
      if (!consoleLine.empty()) handleConsole(consoleLine);
      consoleLine.clear();
    } else if (consoleLine.size() < 64) {
      consoleLine += c;
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  pinMode(pins::kButton, INPUT_PULLUP);
  for (int pin : pins::kDialBits) pinMode(pin, INPUT_PULLUP);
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

  if (!espnow_link::begin(stored.channel)) Serial.println("ERROR: ESP-NOW radio failed to start");
  controller.reset(new tally::ReceiverController(stored.settings, espnow_link::ownMac()));
  scanner.reset(new tally::ChannelScanner(stored.channel));
  Serial.printf("tally receiver %u.%u, id %u\n", tally::kFirmwareMajor, tally::kFirmwareMinor,
                stored.settings.id);
}

void loop() {
  const std::uint32_t now = millis();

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
  controller->onDial(readDial(), now);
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
