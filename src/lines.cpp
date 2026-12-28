#include "lines.h"

#include <string.h>

namespace lines {

// Directions checked against the next stop after Goldbrunnenplatz in the
// timetable of 18-20 December 2026.
Line all[kCount] = {
    {"9", 0x11296F, 0xFFFFFF, Show::Both,
     {"Hirzenbach", "Hirzenbach|Langmauerstrasse|Bahnhof Wiedikon"},
     {"Heuried", "Heuried|Triemli"}},
    {"14", 0x008DC5, 0xFFFFFF, Show::Both,
     {"Seebach", "Seebach|Bahnhof Oerlikon|Bahnhof Wiedikon"},
     {"Triemli", "Triemli"}},
    {"32", 0xCCB2D1, 0x000000, Show::Both,
     {"Holzerhurd", "Holzerhurd|Herdernstrasse"},
     {"Strassenverkehrsamt", "Strassenverkehrsamt"}},
    {"67", 0xFFFFFF, 0x000000, Show::Off,
     {"Bahnhof Wiedikon", "Bahnhof Wiedikon"},
     {"Dunkelhölzli", "Dunkelhölzli"}},
    {"220", 0xFFCC00, 0x000000, Show::Off,
     {"Bahnhof Wiedikon", "Bahnhof Wiedikon"},
     {"Bonstetten-Wettswil", "Bonstetten-Wettswil, Bahnhof"}},
    {"235", 0xFFCC00, 0x000000, Show::Off,
     {"Bahnhof Wiedikon", "Bahnhof Wiedikon"},
     {"Aeugst a.A.",
      "Aeugst a.A., Grossacher|Hausen a.A., Post|Ebertswil, Schulhaus"}},
    {"236", 0xFFCC00, 0x000000, Show::Off,
     {"Bahnhof Wiedikon", "Bahnhof Wiedikon"},
     {"Hausen a.A.",
      "Hausen a.A., Post|Stallikon, Aegerten|Aeugstertal, Kloster"}},
    {"245", 0xFFCC00, 0x000000, Show::Off,
     {"Bahnhof Wiedikon", "Bahnhof Wiedikon"},
     {"Muri AG", "Muri AG, Spital|Muri AG, Bahnhof|Aristau, Dorf"}},
    {"N2", 0x000000, 0xFFFFFF, Show::Both,
     {"Holzerhurd", "Holzerhurd|Waidhof"},
     {"Sihlcity", "Sihlcity"}},
    {"N12", 0x000000, 0xFFFFFF, Show::Both,
     {"Schwamendingerplatz", "Schwamendingerplatz"},
     {"Bahnhof Altstetten", "Bahnhof Altstetten"}},
    {"N14", 0x000000, 0xFFFFFF, Show::Both,
     {"Bahnhofplatz/HB", "Bahnhofplatz/HB"},
     {"Uitikon", "Uitikon, Dorf"}},
};

namespace {

bool contains(const Direction& direction, const char* destination) {
  const size_t length = strlen(destination);
  for (const char* p = direction.destinations; p != nullptr;) {
    const char* end = strchr(p, '|');
    const size_t size = end != nullptr ? end - p : strlen(p);
    if (size == length && strncmp(p, destination, size) == 0) return true;
    p = end != nullptr ? end + 1 : nullptr;
  }
  return false;
}

}  // namespace

bool shows(const char* number, const char* destination) {
  for (const Line& line : all) {
    if (strcmp(line.number, number) != 0) continue;
    switch (line.show) {
      case Show::Off: return false;
      case Show::Both: return true;
      case Show::First: return !contains(line.second, destination);
      case Show::Second: return !contains(line.first, destination);
    }
  }
  return false;
}

bool anyShown() {
  for (const Line& line : all) {
    if (line.show != Show::Off) return true;
  }
  return false;
}

}  // namespace lines
