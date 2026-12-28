#include "touch.h"

#include <Arduino.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>

#include "settings.h"

namespace {

// The CYD wires the touch controller to its own SPI bus.
constexpr int kClk = 25, kMiso = 39, kMosi = 32, kCs = 33;
constexpr int kWidth = 320, kHeight = 240;
constexpr uint32_t kReleaseMs = 80;

SPIClass bus(VSPI);
XPT2046_Touchscreen panel(kCs);
bool pressed = false;
uint32_t lastContact = 0;

}  // namespace

namespace touch {

void begin() {
  bus.begin(kClk, kMiso, kMosi, kCs);
  panel.begin(bus);
  panel.setRotation(1);
}

bool tapped(int& x, int& y) {
  if (!panel.touched()) {
    if (millis() - lastContact > kReleaseMs) pressed = false;
    return false;
  }
  lastContact = millis();
  if (pressed) return false;
  pressed = true;

  const TS_Point p = panel.getPoint();
  x = constrain(map(p.x, 200, 3700, 0, kWidth - 1), 0, kWidth - 1);
  y = constrain(map(p.y, 240, 3800, 0, kHeight - 1), 0, kHeight - 1);
  if (settings::flipped()) {
    x = kWidth - 1 - x;
    y = kHeight - 1 - y;
  }
  Serial.printf("[touch] raw %d,%d -> %d,%d\n", p.x, p.y, x, y);
  return true;
}

}  // namespace touch
