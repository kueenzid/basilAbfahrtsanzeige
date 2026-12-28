#include "display.h"

#include <TFT_eSPI.h>
#include <qrcode.h>

#include "boardlayout.h"
#include "lines.h"
#include "settings.h"

namespace {

constexpr int kWidth = 320;
constexpr int kColumns = 4;
constexpr int kDotSize = 2;
constexpr int kRowHeight = board::kRowHeight * kDotSize;
constexpr int kBoardTop = (240 - board::kRows * kRowHeight) / 2;
static_assert(board::kRows == display::kBoardRows, "row count differs");
constexpr uint16_t kBackground = TFT_BLACK;
constexpr uint16_t kButton = 0x2945;  // dark grey
constexpr uint16_t kMuted = 0x8410;   // mid grey
constexpr uint16_t kGo = 0x0480;      // dark green
constexpr uint16_t kError = 0xF986;   // light red
// One LED: yellow core, orange towards the edge, almost dark in between.
constexpr uint16_t kDotCore = 0xFEE5;
constexpr uint16_t kDotEdge = 0xCC00;
constexpr uint16_t kDotGap = 0x4140;

TFT_eSPI tft;
// Board rows are drawn off-screen first, so updates do not flicker.
TFT_eSprite rowSprite(&tft);

int rowTop(int row) { return kBoardTop + row * kRowHeight; }

void drawDot(int x, int y) {
  const int px = x * kDotSize, py = y * kDotSize;
  rowSprite.drawPixel(px, py, kDotCore);
  rowSprite.drawPixel(px + 1, py, kDotEdge);
  rowSprite.drawPixel(px, py + 1, kDotEdge);
  rowSprite.drawPixel(px + 1, py + 1, kDotGap);
}

void drawButton(const display::Rect& r, const String& label, uint16_t color) {
  tft.fillRoundRect(r.x, r.y, r.w, r.h, 6, color);
  tft.setTextColor(TFT_WHITE, color);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(label, r.x + r.w / 2, r.y + r.h / 2, 4);
}

// The number is centred in the left `textWidth` pixels.
void drawBadge(const lines::Line& line, int x, int y, int w, int h,
               int textWidth, bool on) {
  const uint16_t fill = on ? tft.color24to16(line.background) : kBackground;
  tft.fillRoundRect(x, y, w, h, 6, fill);
  tft.drawRoundRect(x, y, w, h, 6, on ? TFT_WHITE : kButton);
  tft.setTextColor(on ? tft.color24to16(line.text) : kMuted, fill);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(line.number, x + textWidth / 2, y + h / 2 + 1, 4);
}

void drawQr(const char* text, int x, int y, int scale) {
  constexpr int kVersion = 3;  // 29x29 modules, up to 53 bytes
  constexpr int kQuiet = 4;
  QRCode qr;
  uint8_t data[128];
  if (qrcode_initText(&qr, data, kVersion, ECC_LOW, text) != 0) return;
  const int side = (qr.size + 2 * kQuiet) * scale;
  tft.fillRect(x, y, side, side, TFT_WHITE);
  for (int row = 0; row < qr.size; ++row) {
    for (int col = 0; col < qr.size; ++col) {
      if (qrcode_getModule(&qr, col, row)) {
        tft.fillRect(x + (col + kQuiet) * scale, y + (row + kQuiet) * scale,
                     scale, scale, TFT_BLACK);
      }
    }
  }
}

void drawPortalPage(const char* title, const char* code, bool showBack) {
  tft.fillScreen(kBackground);
  tft.setTextColor(TFT_WHITE, kBackground);
  tft.setTextDatum(TL_DATUM);
  tft.drawString(title, 8, 6, 4);
  drawQr(code, 6, 36, 5);
  if (showBack) drawButton(display::kBackButton, "Back", kButton);
}

// Text column next to the QR code; returns the y of the next row.
int sideText(const char* text, int y, uint16_t color) {
  tft.setTextColor(color, kBackground);
  tft.setTextDatum(TL_DATUM);
  tft.drawString(text, 200, y, 2);
  return y + 17;
}

}  // namespace

namespace display {

void begin() {
  tft.init();
  // 119 Hz instead of 73 Hz. The pixels swap polarity with every refresh,
  // which is visible as flicker in fine dot patterns at the lower rate.
  tft.writecommand(ILI9341_FRMCTR1);
  tft.writedata(0x00);
  tft.writedata(0x10);
  applyRotation();
  tft.fillScreen(kBackground);
  rowSprite.createSprite(kWidth, kRowHeight);
}

void applyRotation() { tft.setRotation(settings::flipped() ? 3 : 1); }

Rect lineCell(size_t index) {
  const int col = index % kColumns;
  const int row = index / kColumns;
  return {col * 80, 32 + row * 50, 80, 50};
}

Rect lineCheckbox(size_t index) {
  const Rect cell = lineCell(index);
  return {cell.x + cell.w - 32, cell.y, 32, cell.h};
}

void drawLine(size_t index) {
  const lines::Line& line = lines::all[index];
  const Rect cell = lineCell(index);
  const int x = cell.x + 4, y = cell.y + 4, w = cell.w - 8, h = cell.h - 8;
  constexpr int kBox = 20;
  drawBadge(line, x, y, w, h, w - kBox - 2, line.show != lines::Show::Off);

  // Checkbox: tick = both directions, arrow = only one.
  const int bx = x + w - kBox - 3, by = y + (h - kBox) / 2;
  if (line.show == lines::Show::Off) {
    tft.drawRect(bx, by, kBox, kBox, kMuted);
  } else if (line.show == lines::Show::Both) {
    tft.fillRect(bx, by, kBox, kBox, TFT_GREEN);
    tft.drawWideLine(bx + 4, by + 10, bx + 8, by + 14, 3, TFT_BLACK, TFT_GREEN);
    tft.drawWideLine(bx + 8, by + 14, bx + 15, by + 5, 3, TFT_BLACK, TFT_GREEN);
  } else {
    tft.fillRect(bx, by, kBox, kBox, TFT_ORANGE);
    tft.fillRect(bx + 3, by + 8, 8, 4, TFT_BLACK);
    tft.fillTriangle(bx + 10, by + 3, bx + 10, by + 16, bx + 16, by + 10,
                     TFT_BLACK);
  }
}

Rect choiceButton(int choice) { return {8, 42 + choice * 49, kWidth - 16, 44}; }

void drawDirectionMenu(const lines::Line& line) {
  tft.fillScreen(kBackground);
  drawBadge(line, 8, 4, 72, 32, 72, true);
  tft.setTextColor(TFT_WHITE, kBackground);
  tft.setTextDatum(ML_DATUM);
  tft.drawString("Which direction?", 92, 21, 4);

  const char* const labels[] = {"Both", line.first.label, line.second.label,
                                "Off"};
  for (int i = 0; i < kChoiceCount; ++i) {
    const Rect r = choiceButton(i);
    const uint16_t color = kChoices[i] == line.show ? kGo : kButton;
    tft.fillRoundRect(r.x, r.y, r.w, r.h, 6, color);
    // LED font, because the built-in ones have no umlauts.
    const int left = r.x + (r.w - led::width(labels[i]) * kDotSize) / 2;
    const int top = r.y + (r.h - led::kHeight * kDotSize) / 2;
    led::draw(labels[i], 0, 0, [left, top](int x, int y) {
      tft.fillRect(left + x * kDotSize, top + y * kDotSize, kDotSize, kDotSize,
                   TFT_WHITE);
    });
  }
}

void drawStartButton(int secondsLeft) {
  String label = "Start";
  if (secondsLeft >= 0) label += " " + String(secondsLeft);
  // Only the text, with its background: refilling the button would flash.
  const Rect& r = kStartButton;
  tft.setTextColor(TFT_WHITE, kGo);
  tft.setTextDatum(MC_DATUM);
  tft.setTextPadding(r.w - 12);
  tft.drawString(label, r.x + r.w / 2, r.y + r.h / 2, 4);
  tft.setTextPadding(0);
}

void drawChecklist(int secondsLeft) {
  tft.fillScreen(kBackground);
  tft.setTextColor(TFT_WHITE, kBackground);
  tft.setTextDatum(TC_DATUM);
  tft.drawString("Which lines?", kWidth / 2, 6, 4);
  for (size_t i = 0; i < lines::kCount; ++i) drawLine(i);
  drawButton(kFlipButton, "Flip", kButton);
  drawButton(kWifiButton, "Wi-Fi", kButton);
  drawButton(kStartButton, "", kGo);
  drawStartButton(secondsLeft);
}

void drawMessage(const String& title, const String& detail, bool error) {
  tft.fillScreen(kBackground);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(error ? kError : TFT_WHITE, kBackground);
  tft.drawString(title, kWidth / 2, 70, 4);
  tft.setTextColor(TFT_LIGHTGREY, kBackground);
  tft.drawString(detail, kWidth / 2, 110, 2);
  drawButton(kChangeWifiButton, "Change Wi-Fi", kButton);
}

void drawPortalJoin(const char* ssid, const char* password, bool showBack) {
  char code[64];
  snprintf(code, sizeof(code), "WIFI:T:WPA;S:%s;P:%s;;", ssid, password);
  drawPortalPage("Wi-Fi setup: 1 of 2", code, showBack);

  int y = 40;
  y = sideText("Scan this with", y, TFT_WHITE);
  y = sideText("your phone and", y, TFT_WHITE);
  y = sideText("join the network", y, TFT_WHITE);
  y = sideText("Or by hand:", y + 10, kMuted);
  y = sideText(ssid, y, TFT_LIGHTGREY);
  sideText(password, y, TFT_LIGHTGREY);
}

void drawPortalOpen(const char* address, bool showBack) {
  const String url = String("http://") + address;
  drawPortalPage("Wi-Fi setup: 2 of 2", url.c_str(), showBack);

  int y = 40;
  y = sideText("Pick your Wi-Fi", y, TFT_WHITE);
  y = sideText("on the phone", y, TFT_WHITE);
  y = sideText("No page? Scan", y + 8, kMuted);
  y = sideText("this, or open", y, kMuted);
  y = sideText(address, y, TFT_LIGHTGREY);
  y = sideText("\"No internet\"?", y + 8, kMuted);
  sideText("Stay connected", y, kMuted);
}

void clearBoard() { tft.fillScreen(kBackground); }

int numberWidth(const char* line) { return led::width(line); }

void drawDeparture(int row, const char* line, int columnWidth,
                   const char* destination, int minutes, bool live) {
  rowSprite.fillSprite(kBackground);
  board::drawDeparture(line, columnWidth, destination, minutes, live, drawDot);
  rowSprite.pushSprite(0, rowTop(row));
}

void drawEmptyRow(int row) {
  tft.fillRect(0, rowTop(row), kWidth, kRowHeight, kBackground);
}

void drawRowMessage(int row, const String& text) {
  rowSprite.fillSprite(kBackground);
  board::drawMessage(text.c_str(), drawDot);
  rowSprite.pushSprite(0, rowTop(row));
}

}  // namespace display
