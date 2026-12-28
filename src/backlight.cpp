#include "backlight.h"

#include <Arduino.h>

#include "clock.h"

namespace {

constexpr int kNightFrom = 23;  // hour
constexpr int kNightUntil = 6;
constexpr int kDayLevel = 255;
constexpr int kNightLevel = 18;
constexpr int kChannel = 0;
constexpr uint32_t kFadeStepMs = 4;

int level = kDayLevel;
bool dim = false;
uint32_t lastStep = 0;

bool isNight() {
  if (!clk::valid()) return false;
  const int hour = clk::local().tm_hour;
  return hour >= kNightFrom || hour < kNightUntil;
}

}  // namespace

namespace backlight {

void begin() {
  ledcSetup(kChannel, 5000, 8);
  ledcAttachPin(TFT_BL, kChannel);
  ledcWrite(kChannel, level);
}

void update(bool allowDim) {
  const bool wanted = allowDim && isNight();
  if (wanted != dim) {
    dim = wanted;
    Serial.printf("[light] %s\n", dim ? "night" : "day");
  }
  const int target = dim ? kNightLevel : kDayLevel;
  if (level == target || millis() - lastStep < kFadeStepMs) return;
  lastStep = millis();
  // Fade out slowly, but light up at once when touched.
  level = target > level ? target : level - 1;
  ledcWrite(kChannel, level);
}

bool dimmed() { return dim; }

}  // namespace backlight
