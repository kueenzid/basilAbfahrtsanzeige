#pragma once

#include <string>

#include "ledfont.h"

// Positions on the LED board, in dots, following the ZVV guideline for stop
// displays (14 dots per row, 8 rows on the large type). Plain C++ like the font.
namespace board {

constexpr int kWidth = 160;
constexpr int kRows = 8;
constexpr int kRowHeight = 14;
constexpr int kTop = 2;  // free dots above the letters

// Shortens `name` to `space` dots, ending in "." if something was cut.
inline std::string fit(std::string name, int space) {
  if (led::width(name.c_str()) <= space) return name;
  while (!name.empty()) {
    while (name.size() > 1 && (name.back() & 0xC0) == 0x80) name.pop_back();
    name.pop_back();
    while (!name.empty() && (name.back() == ' ' || name.back() == ',')) {
      name.pop_back();
    }
    if (led::width((name + ".").c_str()) <= space) return name + ".";
  }
  return name;
}

// numberWidth is shared by all rows, so the destinations line up.
template <typename Dot>
void drawDeparture(const char* line, int numberWidth, const char* destination,
                   int minutes, bool live, Dot dot) {
  led::draw(line, numberWidth - led::width(line), kTop, dot);

  // Minutes are right-aligned, followed by a 2 dots wide minute sign.
  constexpr int kSign = kWidth - 3;  // 1 dot margin
  int right = kSign - 7;  // a single digit and the icon start here
  if (minutes <= 0) {
    led::draw(led::kVehicle, right, kTop, dot);
  } else {
    const std::string text = std::to_string(minutes);
    right = kSign - 1 - led::width(text.c_str());
    led::draw(text.c_str(), right, kTop, dot);
    led::draw(live ? "'" : led::kScheduled, kSign, kTop, dot);
  }

  const int left = numberWidth + 3;
  led::draw(fit(destination, right - 1 - left).c_str(), left, kTop, dot);
}

template <typename Dot>
void drawMessage(const char* text, Dot dot) {
  const std::string shown = fit(text, kWidth - 2);
  led::draw(shown.c_str(), (kWidth - led::width(shown.c_str())) / 2, kTop, dot);
}

}  // namespace board
