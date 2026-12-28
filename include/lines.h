#pragma once

#include <stddef.h>
#include <stdint.h>

// The lines that can be chosen in the checklist, each with its two directions.
namespace lines {

enum class Show : uint8_t { Off, Both, First, Second };

struct Direction {
  const char* label;
  // Destinations in this direction as shown on the board, separated by '|'.
  const char* destinations;
};

struct Line {
  const char* number;   // as returned by the API
  uint32_t background;  // 0xRRGGBB, official badge colours
  uint32_t text;
  Show show;  // initial value applies until a choice is saved
  Direction first, second;
};

constexpr size_t kCount = 11;
extern Line all[kCount];

// Whether a departure belongs on the board. Destinations that are in neither
// list, e.g. during construction work, are shown unless the line is off.
bool shows(const char* number, const char* destination);
bool anyShown();

}  // namespace lines
