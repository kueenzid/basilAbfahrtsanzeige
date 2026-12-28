#pragma once

#include <Arduino.h>
#include <time.h>

// Departures from transport.opendata.ch, fetched by a background task.
namespace api {

constexpr size_t kMaxDepartures = 90;

struct Departure {
  char line[6];
  char destination[42];  // UTF-8, written as on the VBZ displays
  time_t planned;
  int16_t delay;  // minutes
  bool live;      // false if only the scheduled time is known

  time_t expected() const { return planned + delay * 60; }
};

void begin();

// Copies upcoming departures of the chosen lines, earliest first. Leaves out
// those further away than the two-digit minutes of the display.
size_t upcoming(Departure* out, size_t max, time_t now);

// Time of the next departure of the chosen lines, however far away; 0 if none
// is known.
time_t nextDeparture(time_t now);

// Time of the last successful fetch, 0 if there was none.
time_t lastSuccess();

}  // namespace api
