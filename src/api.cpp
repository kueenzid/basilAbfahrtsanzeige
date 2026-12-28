#include "api.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include <algorithm>

#include "clock.h"
#include "lines.h"
#include "net.h"

namespace {

using api::Departure;

constexpr char kUrl[] =
    "https://transport.opendata.ch/v1/stationboard?id=8502572&limit=80"
    "&fields[]=stationboard/number"
    "&fields[]=stationboard/to"
    "&fields[]=stationboard/stop/departureTimestamp"
    "&fields[]=stationboard/stop/delay";
// The service refreshes its live data every 30 s and throttles clients that
// ask every few seconds (https://transport.opendata.ch/docs.html#rate-limit).
constexpr uint32_t kPollMs = 30000;
constexpr uint32_t kQuietPollMs = 120000;  // nothing leaves soon, e.g. at night
constexpr int kQuietSeconds = 15 * 60;
constexpr uint32_t kThrottledMs = 60000;  // doubles up to kMaxThrottledMs
constexpr uint32_t kMaxThrottledMs = 600000;
constexpr uint32_t kFirstRetryMs = 4000;  // doubles up to kPollMs
constexpr uint32_t kTimeoutMs = 15000;  // generous, for weak reception
constexpr int kFailuresBeforeReconnect = 4;
constexpr int kMaxMinutes = 99;

SemaphoreHandle_t mutex;
// Guarded by mutex.
Departure departures[api::kMaxDepartures];
size_t departureCount = 0;
time_t successAt = 0;

// Only used by the fetch task.
Departure incoming[api::kMaxDepartures];

// Not gone yet, and on a chosen line and direction.
bool relevant(const Departure& d, time_t now) {
  return d.expected() >= now - 15 && lines::shows(d.line, d.destination);
}

struct Lock {
  Lock() { xSemaphoreTake(mutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mutex); }
};

// Writes names like the VBZ displays do:
//   "Zürich, Triemli"          -> "Triemli"
//   "Zürich Wiedikon, Bahnhof" -> "Bahnhof Wiedikon"
String displayName(String name) {
  if (name.startsWith("Zürich, ")) return name.substring(strlen("Zürich, "));
  if (!name.startsWith("Zürich ")) return name;
  name = name.substring(strlen("Zürich "));
  if (name.endsWith(", Bahnhof")) {
    name = "Bahnhof " + name.substring(0, name.length() - strlen(", Bahnhof"));
  }
  return name;
}

void fail(const char* reason) { Serial.printf("[api] failed: %s\n", reason); }

enum class Result { Ok, NoConnection, Refused };

Result fetch() {
  const uint32_t started = millis();
  WiFiClientSecure client;
  // Public timetable data: no certificate check, so the board keeps working
  // when the server changes its certificate authority.
  client.setInsecure();
  client.setHandshakeTimeout(kTimeoutMs / 1000);

  HTTPClient http;
  http.useHTTP10(true);  // no chunked encoding, so the body can be streamed
  http.setConnectTimeout(kTimeoutMs);
  http.setTimeout(kTimeoutMs);
  http.setUserAgent("esp32-departure-board");
  if (!http.begin(client, kUrl)) {
    fail("no connection");
    return Result::NoConnection;
  }
  const int status = http.GET();
  if (status != HTTP_CODE_OK) {
    char reason[32];
    if (status > 0) {
      snprintf(reason, sizeof(reason), "server error %d", status);
    } else {
      snprintf(reason, sizeof(reason), "no connection (%d)", status);
    }
    http.end();
    fail(reason);
    // An answer means the Wi-Fi is fine, but the server wants to be left alone.
    return status > 0 ? Result::Refused : Result::NoConnection;
  }

  JsonDocument filter;
  JsonObject wanted = filter["stationboard"].add<JsonObject>();
  wanted["number"] = true;
  wanted["to"] = true;
  wanted["stop"]["departureTimestamp"] = true;
  wanted["stop"]["delay"] = true;

  JsonDocument doc;
  const DeserializationError result = deserializeJson(
      doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (result) {
    fail(result.c_str());
    return Result::NoConnection;
  }
  JsonArrayConst board = doc["stationboard"];
  if (board.isNull()) {
    fail("unexpected reply");
    return Result::NoConnection;
  }

  size_t count = 0;
  for (JsonObjectConst entry : board) {
    if (count == api::kMaxDepartures) break;
    Departure& d = incoming[count];
    d.planned = entry["stop"]["departureTimestamp"] | 0L;
    if (d.planned == 0) continue;
    d.delay = entry["stop"]["delay"] | 0;
    d.live = !entry["stop"]["delay"].isNull();
    strlcpy(d.line, entry["number"] | "?", sizeof(d.line));
    strlcpy(d.destination, displayName(entry["to"] | "").c_str(),
            sizeof(d.destination));
    ++count;
  }
  std::stable_sort(incoming, incoming + count,
                   [](const Departure& a, const Departure& b) {
                     return a.expected() < b.expected();
                   });
  {
    Lock lock;
    std::copy(incoming, incoming + count, departures);
    departureCount = count;
    successAt = time(nullptr);
  }
  Serial.printf("[api] %u departures in %lu ms, heap %u (min %u), stack %u\n",
                count, millis() - started, ESP.getFreeHeap(),
                ESP.getMinFreeHeap(), uxTaskGetStackHighWaterMark(nullptr));
  return Result::Ok;
}

void logNext() {
  static Departure next[8];
  const time_t now = time(nullptr);
  const size_t count = api::upcoming(next, 8, now);
  for (size_t i = 0; i < count; ++i) {
    Serial.printf("[api]   %-3s %-28s %3ld min  +%d %s\n", next[i].line,
                  next[i].destination, (next[i].expected() - now) / 60,
                  next[i].delay, next[i].live ? "live" : "scheduled");
  }
}

uint32_t pollInterval() {
  const time_t now = time(nullptr);
  const time_t next = api::nextDeparture(now);
  return next == 0 || next - now > kQuietSeconds ? kQuietPollMs : kPollMs;
}

void run(void*) {
  uint32_t retryMs = kFirstRetryMs;
  uint32_t throttledMs = kThrottledMs;
  int failures = 0;
  for (;;) {
    if (!net::connected() || !clk::valid()) {
      delay(500);
      continue;
    }
    switch (fetch()) {
      case Result::Ok:
        logNext();
        retryMs = kFirstRetryMs;
        throttledMs = kThrottledMs;
        failures = 0;
        delay(pollInterval());
        break;
      case Result::NoConnection:
        if (++failures % kFailuresBeforeReconnect == 0) net::requestReconnect();
        delay(retryMs);
        retryMs = min(retryMs * 2, kPollMs);
        break;
      case Result::Refused:
        Serial.printf("[api] waiting %lu s\n", throttledMs / 1000);
        delay(throttledMs);
        throttledMs = min(throttledMs * 2, kMaxThrottledMs);
        break;
    }
  }
}

}  // namespace

namespace api {

void begin() {
  mutex = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(run, "api", 12288, nullptr, 1, nullptr, 0);
}

size_t upcoming(Departure* out, size_t max, time_t now) {
  Lock lock;
  size_t count = 0;
  for (size_t i = 0; i < departureCount && count < max; ++i) {
    const Departure& d = departures[i];
    if (!relevant(d, now)) continue;
    if ((d.expected() - now) / 60 > kMaxMinutes) break;
    out[count++] = d;
  }
  return count;
}

time_t nextDeparture(time_t now) {
  Lock lock;
  for (size_t i = 0; i < departureCount; ++i) {
    if (relevant(departures[i], now)) return departures[i].expected();
  }
  return 0;
}

time_t lastSuccess() {
  Lock lock;
  return successAt;
}

}  // namespace api
