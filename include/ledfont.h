#pragma once

// Dot-matrix font of the VBZ departure displays. Plain C++, so it can also be
// rendered on a PC.
namespace led {

constexpr int kHeight = 12;  // dots, including umlaut dots and descenders

// Stands for the vehicle icon shown when a tram or bus is arriving.
constexpr char kVehicle[] = "\x01";
// Narrow minute sign for scheduled times; "'" is the one for live times.
constexpr char kScheduled[] = "\x02";

struct Glyph {
  const char* character;  // UTF-8
  int top;                // first dot row, 0..11; capitals start at 1
  const char* rows;       // '#' = lit, rows separated by '|'
};

// Returns the glyph at `text` and moves `text` past the character.
const Glyph& next(const char*& text);
int width(const Glyph& glyph);
int width(const char* text);

// Calls dot(x, y) for every lit dot.
template <typename Dot>
void draw(const char* text, int x, int y, Dot dot) {
  while (*text != '\0') {
    const Glyph& glyph = next(text);
    int col = 0, row = glyph.top;
    for (const char* p = glyph.rows; *p != '\0'; ++p) {
      if (*p == '|') {
        ++row;
        col = 0;
        continue;
      }
      if (*p == '#') dot(x + col, y + row);
      ++col;
    }
    x += width(glyph) + 1;
  }
}

}  // namespace led
