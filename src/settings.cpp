#include "settings.h"

#include <Preferences.h>

#include "lines.h"

namespace {
Preferences prefs;
bool isFlipped = false;

String lineKey(const lines::Line& line) { return String("show") + line.number; }
}  // namespace

namespace settings {

void begin() {
  prefs.begin("tramli", false);
  isFlipped = prefs.getBool("flip", false);
  for (auto& line : lines::all) {
    const uint8_t saved = prefs.getUChar(lineKey(line).c_str(), 0xFF);
    if (saved <= static_cast<uint8_t>(lines::Show::Second)) {
      line.show = static_cast<lines::Show>(saved);
    }
  }
}

bool flipped() { return isFlipped; }

void setFlipped(bool flipped) {
  isFlipped = flipped;
  prefs.putBool("flip", flipped);
}

void saveLines() {
  for (const auto& line : lines::all) {
    prefs.putUChar(lineKey(line).c_str(), static_cast<uint8_t>(line.show));
  }
}

void clear() { prefs.clear(); }

}  // namespace settings
