#include "station_panel.h"

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <SPI.h>

#include <cstdio>
#include <string>
#include <vector>

#include "pins.h"

namespace station_panel {
namespace {

// 1.9" IPS, ST7789, 170 x 320, used in landscape (320 x 170). CS is tied to
// GND on the panel board, reset comes from an RC on the panel's RST pin.
Adafruit_ST7789 tft(&SPI, -1, pins::kTftDc, -1);
Adafruit_NeoPixel statusLed(1, pins::kStatusLed, NEO_GRB + NEO_KHZ800);

constexpr int kW = 320;
constexpr int kH = 170;

// RGB565 colours.
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
constexpr uint16_t kBg = rgb(0, 0, 0);
constexpr uint16_t kBar = rgb(28, 32, 38);
constexpr uint16_t kText = rgb(235, 235, 235);
constexpr uint16_t kDim = rgb(120, 126, 134);
constexpr uint16_t kTileIdle = rgb(44, 48, 54);
constexpr uint16_t kTileOff = rgb(18, 20, 23);
constexpr uint16_t kProgram = rgb(220, 30, 40);
constexpr uint16_t kPreview = rgb(20, 170, 80);
constexpr uint16_t kAmber = rgb(240, 170, 0);
constexpr uint16_t kBlue = rgb(40, 110, 230);
constexpr uint16_t kSelect = rgb(40, 90, 170);

tally::StationUi ui;
tally::PowerKey powerKey;
tally::QuadratureDecoder decoder(hw::kEncoderTransitionsPerDetent);
volatile int pendingSteps = 0;
portMUX_TYPE stepsMux = portMUX_INITIALIZER_UNLOCKED;
bool asleep = false;  // display state actually applied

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
Button onOffKey{pins::kPowerButton};
bool backFired = false;

void setBacklight(std::uint8_t level) { ledcWrite(pins::kTftBacklight, level); }

// --- Drawing ---------------------------------------------------------------
//
// The panel has no frame buffer (320 x 170 x 2 bytes would cost 106 KB of
// RAM), so each element is redrawn only when its content changed. A change
// of screen clears everything.

std::vector<std::string> drawn;  // per element: what is on the glass
std::string drawnScreen;

bool changed(std::size_t element, const std::string& key) {
  if (drawn.size() <= element) drawn.resize(element + 1, std::string("\x01"));
  if (drawn[element] == key) return false;
  drawn[element] = key;
  return true;
}

int textWidth(const std::string& text) {
  int16_t x1, y1;
  uint16_t w, h;
  tft.getTextBounds(text.c_str(), 0, 0, &x1, &y1, &w, &h);
  return static_cast<int>(w);
}

void text(int x, int baseline, const std::string& s, uint16_t color, const GFXfont* font) {
  tft.setFont(font);
  tft.setTextColor(color);
  tft.setCursor(x, baseline);
  tft.print(s.c_str());
}

void textCentered(int cx, int baseline, const std::string& s, uint16_t color,
                  const GFXfont* font) {
  tft.setFont(font);
  text(cx - textWidth(s) / 2, baseline, s, color, font);
}

void drawTitle(const std::string& title) {
  if (!changed(0, title)) return;
  tft.fillRect(0, 0, kW, 26, kBar);
  text(8, 19, title, kText, &FreeSans9pt7b);
}

void drawBottomLine(std::size_t element, const std::string& s, uint16_t fg, uint16_t bg) {
  char key[8];
  std::snprintf(key, sizeof key, "%04x%04x", fg, bg);
  if (!changed(element, s + key)) return;
  tft.fillRect(0, kH - 22, kW, 22, bg);
  text(8, kH - 6, s, fg, &FreeSans9pt7b);
}

void drawHome(const tally::Screen& s, const tally::StationView& v, std::uint32_t now) {
  // Header: source state as a coloured dot, then the title.
  const uint16_t dot = v.sourceType == tally::SourceType::None ? kDim
                       : v.sourceConnected                    ? kPreview
                                                              : kProgram;
  const bool pairing = v.pairingSeconds > 0;
  char pair[16] = "";
  if (pairing) std::snprintf(pair, sizeof pair, "Pair %lus", static_cast<unsigned long>(v.pairingSeconds));
  char key[24];
  std::snprintf(key, sizeof key, "%04x|%s", dot, pair);
  if (changed(0, s.title + key)) {
    tft.fillRect(0, 0, kW, 26, kBar);
    tft.fillCircle(12, 13, 6, dot);
    text(24, 19, s.title, kText, &FreeSans9pt7b);
    if (pairing) {
      tft.fillRoundRect(kW - 84, 3, 80, 20, 4, kBlue);
      textCentered(kW - 44, 18, pair, kText, &FreeSans9pt7b);
    }
  }

  // Cameras 1..16 in two rows of eight.
  bool online[tally::kStationGridSlots] = {};
  for (const auto& r : v.receivers) {
    if (r.online && tally::isValidReceiverId(r.id) && r.id <= tally::kStationGridSlots) {
      online[r.id - 1] = true;
    }
  }
  constexpr int kTileW = 38, kTileH = 54, kGap = 2, kTop = 31;
  for (std::size_t i = 0; i < tally::kStationGridSlots; ++i) {
    uint16_t fill = online[i] ? kTileIdle : kTileOff;
    uint16_t fg = online[i] ? kText : kDim;
    if (v.tally[i] == tally::TallyState::Program) {
      fill = kProgram;
      fg = kText;
    } else if (v.tally[i] == tally::TallyState::Preview) {
      fill = kPreview;
      fg = kText;
    }
    char tileKey[12];
    std::snprintf(tileKey, sizeof tileKey, "%04x%04x", fill, fg);
    if (!changed(1 + i, tileKey)) continue;
    const int x = 1 + static_cast<int>(i % 8) * (kTileW + kGap);
    const int y = kTop + static_cast<int>(i / 8) * (kTileH + kGap);
    tft.fillRoundRect(x, y, kTileW, kTileH, 5, fill);
    char num[4];
    std::snprintf(num, sizeof num, "%u", static_cast<unsigned>(i + 1));
    textCentered(x + kTileW / 2, y + kTileH / 2 + 8, num, fg, &FreeSansBold12pt7b);
  }

  // Footer: a warning blinks amber so it is noticed from a distance.
  const std::size_t footer = 1 + tally::kStationGridSlots;
  if (s.footerAlert && (now / 600) % 2 == 0) {
    drawBottomLine(footer, s.footer, kBg, kAmber);
  } else {
    drawBottomLine(footer, s.footer, s.footerAlert ? kAmber : kDim, kBg);
  }
}

void drawList(const tally::Screen& s) {
  drawTitle(s.title);
  constexpr int kRows = 6, kRowH = 24, kTop = 28;
  const int n = static_cast<int>(s.lines.size());
  int first = s.selected - kRows + 1;
  if (first < 0) first = 0;
  for (int row = 0; row < kRows; ++row) {
    const int i = first + row;
    const bool has = i < n;
    const bool sel = has && i == s.selected;
    const std::string line = has ? s.lines[i] : std::string();
    if (!changed(1 + row, line + (sel ? "\x02" : ""))) continue;
    const int y = kTop + row * kRowH;
    tft.fillRect(0, y, kW, kRowH, sel ? kSelect : kBg);
    if (has) text(10, y + 17, line, kText, &FreeSans9pt7b);
  }
  // Scroll hint: more entries below or above.
  const std::string more = std::string(first > 0 ? "^" : " ") + (first + kRows < n ? "v" : " ");
  if (changed(1 + kRows, more)) {
    tft.fillRect(kW - 14, kTop, 14, kRows * kRowH, kBg);
    if (first > 0) tft.fillTriangle(kW - 11, kTop + 10, kW - 3, kTop + 10, kW - 7, kTop + 4, kDim);
    if (first + kRows < n) {
      const int yb = kTop + kRows * kRowH;
      tft.fillTriangle(kW - 11, yb - 10, kW - 3, yb - 10, kW - 7, yb - 4, kDim);
    }
  }
}

void drawValue(const tally::Screen& s) {
  drawTitle(s.title);
  if (changed(1, s.value)) {
    tft.fillRect(0, 30, kW, 100, kBg);
    textCentered(kW / 2, 100, s.value, kText, &FreeSansBold24pt7b);
  }
  drawBottomLine(2, s.hint, kDim, kBg);
}

void drawText(const tally::Screen& s) {
  drawTitle(s.title);
  constexpr int kLines = 5;
  const bool hint = !s.hint.empty();
  for (int i = 0; i < kLines; ++i) {
    // The last line gives way to the hint.
    const bool show = static_cast<std::size_t>(i) < s.lines.size() && !(hint && i == kLines - 1);
    const std::string line = show ? s.lines[i] : std::string();
    if (!changed(1 + i, line)) continue;
    const int y = 30 + i * 22;
    tft.fillRect(0, y, kW, 22, kBg);
    text(10, y + 16, line, kText, &FreeSans9pt7b);
  }
  if (hint) drawBottomLine(1 + kLines, s.hint, kDim, kBg);
}

void draw(const tally::StationView& v, std::uint32_t now) {
  static std::uint32_t last = 0;
  if (now - last < 50) return;  // up to 20 fps, only changes are sent
  last = now;
  const tally::Screen s = ui.screen(v, now);
  // A new screen (kind or page title) starts on a clear display.
  const std::string screenKey = std::to_string(static_cast<int>(s.kind)) + "|" +
                                (s.kind == tally::Screen::Kind::Home ? std::string() : s.title);
  if (screenKey != drawnScreen) {
    drawnScreen = screenKey;
    drawn.clear();
    tft.fillScreen(kBg);
  }
  switch (s.kind) {
    case tally::Screen::Kind::Home: drawHome(s, v, now); break;
    case tally::Screen::Kind::List: drawList(s); break;
    case tally::Screen::Kind::Value: drawValue(s); break;
    case tally::Screen::Kind::Text: drawText(s); break;
  }
}

void applyStandby(bool standby) {
  if (standby == asleep) return;
  asleep = standby;
  if (standby) {
    setBacklight(0);
    tft.enableDisplay(false);
    tft.enableSleep(true);
  } else {
    tft.enableSleep(false);
    tft.enableDisplay(true);
    drawnScreen.clear();  // redraw everything
    setBacklight(hw::kBacklightLevel);
  }
}

}  // namespace

void begin() {
  pinMode(pins::kEncoderA, INPUT_PULLUP);
  pinMode(pins::kEncoderB, INPUT_PULLUP);
  pinMode(pins::kEncoderSwitch, INPUT);  // input only, 10k pull-up on the board
  pinMode(pins::kPairButton, INPUT);     // input only, pull-up on the board
  pinMode(pins::kPowerButton, INPUT_PULLUP);
  decoder.reset(digitalRead(pins::kEncoderA), digitalRead(pins::kEncoderB));
  attachInterrupt(digitalPinToInterrupt(pins::kEncoderA), onEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(pins::kEncoderB), onEncoder, CHANGE);

  statusLed.begin();
  statusLed.setBrightness(hw::kStatusLedBrightness);
  statusLed.clear();
  statusLed.show();

  // Backlight dark until the first picture is drawn.
  ledcAttach(pins::kTftBacklight, 5000, 8);
  setBacklight(0);
  SPI.begin(pins::kTftSck, -1, pins::kTftMosi, -1);
  tft.setSPISpeed(hw::kTftSpiHz);
  tft.init(170, 320, hw::kTftSpiMode);
  tft.setRotation(hw::kTftRotation);
  tft.setTextWrap(false);
  tft.fillScreen(kBg);
  setBacklight(hw::kBacklightLevel);
}

bool standby() { return powerKey.standby(); }

void setStandby(bool on) {
  powerKey.setStandby(on);
  applyStandby(on);
}

std::vector<tally::StationAction> poll(const tally::StationView& view, std::uint32_t now) {
  onOffKey.update(now);
  switch (powerKey.update(onOffKey.stable, now)) {
    case tally::PowerKey::Event::Home: ui.onHomeKey(now); break;
    case tally::PowerKey::Event::Wake: ui.onHomeKey(now); break;
    default: break;
  }

  const int steps = takeSteps();
  const int k = knob.update(now);
  const int p = pairKey.update(now);

  if (powerKey.standby()) {
    // Dark: the knob and the pair key only wake the station.
    if (k == 1 || p == 1) {
      powerKey.setStandby(false);
      ui.onHomeKey(now);
      backFired = true;  // the knob's release must not click
    }
  } else {
    if (steps != 0) ui.onTurn(steps, view, now);
    if (k == 1) backFired = false;
    if (knob.stable && !backFired && now - knob.pressedAtMs >= hw::kBackHoldMs) {
      backFired = true;
      ui.onBack(now);
    }
    if (k == -1 && !backFired) ui.onClick(view, now);
    if (p == 1) ui.onPairButton(view, now);
  }
  applyStandby(powerKey.standby());

  ui.poll(view, now);
  if (!asleep) draw(view, now);

  // Light ring of the on/off key; the view carries the standby state from
  // the last loop, so ask the key directly.
  tally::StationView ledView = view;
  ledView.standby = powerKey.standby();
  static tally::Rgb lastLed{1, 2, 3};
  const tally::Rgb led = tally::stationLedColor(ledView, now);
  if (led != lastLed) {
    statusLed.setPixelColor(0, statusLed.Color(led.r, led.g, led.b));
    statusLed.show();
    lastLed = led;
  }
  return ui.takeActions();
}

}  // namespace station_panel
