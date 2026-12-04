// Tally receiver firmware (Seeed XIAO ESP32-S3).
//
// Listens for tally frames over ESP-NOW and shows the state of its own
// number on the front ring (audience) and the back LED and display (camera
// operator). Reports battery and signal to the bridge every 2 s.
//
// Button: short press cycles the front brightness; hold 1.5 s to choose the
// number (short presses count up, hold again to save).
// Serial console (115200): id <n> | network <n> | preview on|off | info
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <U8g2lib.h>
#include <Wire.h>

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
U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE, pins::kScl, pins::kSda);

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
  const std::uint8_t brightness = controller->settings().brightness;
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

void showDisplay(std::uint32_t now) {
  static std::uint32_t lastDraw = 0;
  if (now - lastDraw < 100) return;  // 10 fps is plenty
  lastDraw = now;
  const tally::DisplayModel d = controller->display(now);

  display.clearBuffer();
  char num[4] = "--";
  if (tally::isValidReceiverId(d.id)) std::snprintf(num, sizeof num, "%u", d.id);
  if (!d.idBlink) {
    display.setFont(u8g2_font_logisoso42_tn);
    display.drawStr(0, 46, num);
  }
  display.setFont(u8g2_font_7x14B_tf);
  const char* state = "";
  switch (d.mode) {
    case tally::DisplayModel::Mode::SelectId: state = "NUMMER?"; break;
    case tally::DisplayModel::Mode::NoSignal: state = "KEIN FUNK"; break;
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
  if (d.batteryPercent == 255) {
    std::snprintf(line, sizeof line, "Akku ?");
  } else {
    std::snprintf(line, sizeof line, "Akku %u%%%s", d.batteryPercent, d.usbPower ? " USB" : "");
  }
  display.drawStr(0, 63, line);
  if (d.mode != tally::DisplayModel::Mode::NoSignal) {
    std::snprintf(line, sizeof line, "%d dBm", d.rssi);
    display.drawStr(80, 63, line);
  }
  display.sendBuffer();
}

void readBattery(std::uint32_t now) {
  static std::uint32_t last = 0;
  if (now - last < 1000 && last != 0) return;
  last = now;
  std::uint32_t sum = 0;
  for (int i = 0; i < 16; ++i) sum += analogReadMilliVolts(pins::kBatteryAdc);
  const auto mv = static_cast<std::uint16_t>(sum / 16 * hw::kBatteryDivider);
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
    Serial.printf("id %u, network %u, channel %u%s, brightness %u, front preview %s\n",
                  controller->settings().id, controller->settings().networkId, scanner->channel(),
                  scanner->searching() ? " (searching)" : "", controller->settings().brightness,
                  controller->settings().frontShowsPreview ? "on" : "off");
    Serial.printf("frames %lu, lost %lu, queue drops %lu\n",
                  static_cast<unsigned long>(controller->link().receivedFrames()),
                  static_cast<unsigned long>(controller->link().lostFrames()),
                  static_cast<unsigned long>(espnow_link::droppedPackets()));
    return;
  }
  tally::ReceiverSettings s = controller->settings();
  if (cmd == "id" && std::sscanf(arg, "%u", &value) == 1 && value <= tally::kMaxReceivers) {
    s.id = static_cast<tally::ReceiverId>(value);
  } else if (cmd == "network" && std::sscanf(arg, "%u", &value) == 1 && value >= 1 && value <= 65535) {
    s.networkId = static_cast<std::uint16_t>(value);
  } else if (cmd == "preview" && (std::string(arg) == "on" || std::string(arg) == "off")) {
    s.frontShowsPreview = std::string(arg) == "on";
  } else {
    Serial.println("commands: info | id <0-40> | network <1-65535> | preview on|off");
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
  analogSetPinAttenuation(pins::kBatteryAdc, ADC_11db);

  front.begin();
  back.begin();
  front.clear();
  front.show();
  back.clear();
  back.show();
  display.begin();

  stored = receiver_settings::load();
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
    tally::FrameHeader header;
    const bool tallyFrame = tally::peekHeader(packet.data, packet.len, header) == tally::DecodeResult::Ok &&
                            header.type == tally::FrameType::Tally &&
                            header.networkId == controller->settings().networkId;
    controller->onRadioFrame(packet.data, packet.len, packet.rssi, now);
    if (tallyFrame) {
      lastFrameMs = now;
      everReceived = true;
    }
  }

  if (scanner->poll(now, lastFrameMs, everReceived)) {
    espnow_link::setChannel(scanner->channel());
  } else if (!scanner->searching() && everReceived && scanner->channel() != stored.channel &&
             now - lastFrameMs < 200) {
    stored.channel = scanner->channel();  // remember the channel that works
    saveSettings();
  }

  controller->onButton(digitalRead(pins::kButton) == LOW, now);
  if (controller->takeSettingsChanged()) saveSettings();

  readBattery(now);
  std::uint8_t buf[tally::kMaxFrameSize];
  const std::size_t n = controller->pollStatus(now, buf, sizeof buf);
  if (n > 0 && !scanner->searching()) espnow_link::broadcast(buf, n);

  showLeds(now);
  showDisplay(now);
  pollConsole();
  delay(1);
}
