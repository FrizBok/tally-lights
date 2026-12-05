#include "station_panel.h"

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <U8g2lib.h>
#include <Wire.h>

#include <cstdio>

#include "pins.h"

namespace station_panel {
namespace {

// 1.3" SH1106 module. For a 0.96" SSD1306 use
// U8G2_SSD1306_128X64_NONAME_F_HW_I2C with the same arguments.
U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, pins::kOledScl, pins::kOledSda);
bool haveDisplay = false;
Adafruit_NeoPixel statusLed(1, pins::kStatusLed, NEO_GRB + NEO_KHZ800);

tally::StationUi ui;
tally::QuadratureDecoder decoder(hw::kEncoderTransitionsPerDetent);
volatile int pendingSteps = 0;
portMUX_TYPE stepsMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR onEncoder() {
  const int step = decoder.update(digitalRead(pins::kEncoderA), digitalRead(pins::kEncoderB));
  if (step != 0) {
    portENTER_CRITICAL_ISR(&stepsMux);
    pendingSteps += step;
    portEXIT_CRITICAL_ISR(&stepsMux);
  }
}

int takeSteps() {
  portENTER_CRITICAL(&stepsMux);
  const int s = pendingSteps;
  pendingSteps = 0;
  portEXIT_CRITICAL(&stepsMux);
  return s;
}

// Debounced button: reports press start, release and hold time.
struct Button {
  int pin;
  bool stable = false;  // pressed
  bool raw = false;
  std::uint32_t changedMs = 0;
  std::uint32_t pressedAtMs = 0;

  // Returns +1 on press, -1 on release, 0 otherwise.
  int update(std::uint32_t now) {
    const bool r = digitalRead(pin) == LOW;
    if (r != raw) {
      raw = r;
      changedMs = now;
    }
    if (raw != stable && now - changedMs >= 30) {
      stable = raw;
      if (stable) pressedAtMs = now;
      return stable ? 1 : -1;
    }
    return 0;
  }
};

Button knob{pins::kEncoderSwitch};
Button pairKey{pins::kPairButton};
bool backFired = false;

// --- Drawing ---------------------------------------------------------------

void drawTitle(const std::string& text) {
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawBox(0, 0, 128, 11);
  oled.setDrawColor(0);
  oled.drawStr(2, 9, text.c_str());
  oled.setDrawColor(1);
}

void drawHome(const tally::Screen& s, const tally::StationView& v, std::uint32_t now) {
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(0, 9, s.title.c_str());
  if (v.pairingSeconds > 0 && (now / 500) % 2 == 0) oled.drawStr(110, 9, "((o");

  // Cameras 1..16 in two rows of eight.
  bool online[tally::kStationGridSlots] = {};
  for (const auto& r : v.receivers) {
    if (r.online && tally::isValidReceiverId(r.id) && r.id <= tally::kStationGridSlots) {
      online[r.id - 1] = true;
    }
  }
  oled.setFont(u8g2_font_5x7_tf);
  for (std::size_t i = 0; i < tally::kStationGridSlots; ++i) {
    const int x = static_cast<int>(i % 8) * 16;
    const int y = 14 + static_cast<int>(i / 8) * 19;
    char num[4];
    std::snprintf(num, sizeof num, "%u", static_cast<unsigned>(i + 1));
    const int tx = x + (16 - oled.getStrWidth(num)) / 2;
    if (v.tally[i] == tally::TallyState::Program) {
      oled.drawBox(x + 1, y, 14, 17);
      oled.setDrawColor(0);
      oled.drawStr(tx, y + 12, num);
      oled.setDrawColor(1);
    } else if (v.tally[i] == tally::TallyState::Preview) {
      oled.drawFrame(x + 1, y, 14, 17);
      oled.drawFrame(x + 2, y + 1, 12, 15);
      oled.drawStr(tx, y + 12, num);
    } else {
      if (online[i]) oled.drawFrame(x + 1, y, 14, 17);
      oled.drawStr(tx, y + 12, num);
    }
  }

  oled.setFont(u8g2_font_6x10_tf);
  if (s.footerAlert) {
    // Blink so a warning is noticed from a distance.
    if ((now / 600) % 2 == 0) {
      oled.drawBox(0, 54, 128, 10);
      oled.setDrawColor(0);
      oled.drawStr(2, 63, s.footer.c_str());
      oled.setDrawColor(1);
    } else {
      oled.drawStr(2, 63, s.footer.c_str());
    }
  } else {
    oled.drawStr(0, 63, s.footer.c_str());
  }
}

void drawList(const tally::Screen& s) {
  drawTitle(s.title);
  oled.setFont(u8g2_font_6x10_tf);
  constexpr int kRows = 5;
  const int n = static_cast<int>(s.lines.size());
  int first = s.selected - kRows + 1;
  if (first < 0) first = 0;
  for (int row = 0; row < kRows && first + row < n; ++row) {
    const int i = first + row;
    const int y = 13 + row * 10;
    if (i == s.selected) {
      oled.drawBox(0, y, 128, 10);
      oled.setDrawColor(0);
    }
    oled.drawStr(2, y + 8, s.lines[i].c_str());
    oled.setDrawColor(1);
  }
}

void drawValue(const tally::Screen& s) {
  drawTitle(s.title);
  oled.setFont(u8g2_font_logisoso24_tf);
  const int w = oled.getStrWidth(s.value.c_str());
  oled.drawStr((128 - w) / 2, 44, s.value.c_str());
  oled.setFont(u8g2_font_6x10_tf);
  oled.drawStr(0, 63, s.hint.c_str());
}

void drawText(const tally::Screen& s) {
  drawTitle(s.title);
  oled.setFont(u8g2_font_6x10_tf);
  for (std::size_t i = 0; i < s.lines.size() && i < 4; ++i) {
    oled.drawStr(0, 22 + static_cast<int>(i) * 10, s.lines[i].c_str());
  }
  if (s.lines.size() > 4 && s.hint.empty()) oled.drawStr(0, 62, s.lines[4].c_str());
  if (!s.hint.empty()) oled.drawStr(0, 63, s.hint.c_str());
}

void draw(const tally::StationView& v, std::uint32_t now) {
  static std::uint32_t last = 0;
  if (now - last < 100) return;  // 10 fps
  last = now;
  const tally::Screen s = ui.screen(v, now);
  oled.clearBuffer();
  switch (s.kind) {
    case tally::Screen::Kind::Home: drawHome(s, v, now); break;
    case tally::Screen::Kind::List: drawList(s); break;
    case tally::Screen::Kind::Value: drawValue(s); break;
    case tally::Screen::Kind::Text: drawText(s); break;
  }
  oled.sendBuffer();
}

}  // namespace

void begin() {
  pinMode(pins::kEncoderA, INPUT_PULLUP);
  pinMode(pins::kEncoderB, INPUT_PULLUP);
  pinMode(pins::kEncoderSwitch, INPUT_PULLUP);
  pinMode(pins::kPairButton, INPUT);  // pull-up on the board
  decoder.reset(digitalRead(pins::kEncoderA), digitalRead(pins::kEncoderB));
  attachInterrupt(digitalPinToInterrupt(pins::kEncoderA), onEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(pins::kEncoderB), onEncoder, CHANGE);

  statusLed.begin();
  statusLed.setBrightness(hw::kStatusLedBrightness);
  statusLed.clear();
  statusLed.show();

  Wire.begin(pins::kOledSda, pins::kOledScl);
  Wire.beginTransmission(0x3C);
  haveDisplay = Wire.endTransmission() == 0;
  if (haveDisplay) {
    oled.begin();
    oled.setContrast(160);
  } else {
    Serial.println("panel: no OLED found at 0x3C (station works without it)");
  }
}

bool displayFound() { return haveDisplay; }

std::vector<tally::StationAction> poll(const tally::StationView& view, std::uint32_t now) {
  const int steps = takeSteps();
  if (steps != 0) ui.onTurn(steps, view, now);

  const int k = knob.update(now);
  if (k == 1) backFired = false;
  if (knob.stable && !backFired && now - knob.pressedAtMs >= hw::kBackHoldMs) {
    backFired = true;
    ui.onBack(now);
  }
  if (k == -1 && !backFired) ui.onClick(view, now);

  if (pairKey.update(now) == 1) ui.onPairButton(view, now);

  ui.poll(view, now);
  if (haveDisplay) draw(view, now);

  static tally::Rgb lastLed{1, 2, 3};
  const tally::Rgb led = tally::stationLedColor(view, now);
  if (led != lastLed) {
    statusLed.setPixelColor(0, statusLed.Color(led.r, led.g, led.b));
    statusLed.show();
    lastLed = led;
  }
  return ui.takeActions();
}

}  // namespace station_panel
