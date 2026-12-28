#include <Arduino.h>
#include <WiFi.h>

#include "api.h"
#include "backlight.h"
#include "clock.h"
#include "display.h"
#include "lines.h"
#include "net.h"
#include "settings.h"
#include "touch.h"

namespace {

constexpr uint32_t kAutoStartMs = 30000;
constexpr uint32_t kSlowConnectMs = 20000;
// Phones drop off briefly while deciding whether to stay on the network.
constexpr uint32_t kPhoneGraceMs = 15000;
constexpr uint32_t kResetHoldMs = 5000;
constexpr int kBootButton = 0;
constexpr int kStaleSeconds = 300;
constexpr uint32_t kRestartAfterMs = 30 * 60 * 1000;
constexpr uint32_t kWakeMs = 30000;
// Return to the board if somebody opens a menu and walks away.
constexpr uint32_t kChecklistIdleMs = 60000;
constexpr uint32_t kPortalIdleMs = 5 * 60 * 1000;

enum class Screen { Checklist, Direction, Connecting, Portal, Board };
enum class Status { None, Connecting, Failing, WaitingForTime };

Screen screen = Screen::Checklist;
size_t chosenLine = 0;  // for the direction menu
uint32_t enteredAt = 0;
uint32_t lastTap = 0;
bool countingDown = false;
int lastSecond = -1;
Status shownStatus = Status::None;
bool shownPhone = false;
uint32_t phoneSeenAt = 0;
String shownRows[display::kBoardRows];

void forgetRows() {
  for (String& row : shownRows) row = "";
}

void drawPortal() {
  if (shownPhone) {
    display::drawPortalOpen(net::portalAddress(), net::hasCredentials());
  } else {
    display::drawPortalJoin(net::portalSsid(), net::portalPassword(),
                            net::hasCredentials());
  }
}

void enter(Screen next) {
  static const char* const names[] = {"checklist", "direction", "connecting",
                                      "setup", "board"};
  Serial.printf("[main] screen: %s\n", names[static_cast<int>(next)]);
  const Screen previous = screen;
  screen = next;
  enteredAt = millis();
  lastSecond = -1;
  shownStatus = Status::None;
  switch (next) {
    case Screen::Checklist:
      // Somebody is choosing lines, so do not start while they are at it.
      countingDown = previous != Screen::Direction;
      display::drawChecklist(countingDown ? kAutoStartMs / 1000 : -1);
      break;
    case Screen::Direction:
      display::drawDirectionMenu(lines::all[chosenLine]);
      break;
    case Screen::Portal:
      net::startPortal();
      shownPhone = false;
      drawPortal();
      break;
    case Screen::Board:
      display::clearBoard();
      forgetRows();
      break;
    case Screen::Connecting:
      break;  // drawn by runConnecting()
  }
}

void leaveChecklist() {
  Serial.print("[main] lines:");
  for (const auto& line : lines::all) {
    if (line.show == lines::Show::Off) continue;
    Serial.printf(" %s", line.number);
    if (line.show == lines::Show::First) Serial.printf(">%s", line.first.label);
    if (line.show == lines::Show::Second) {
      Serial.printf(">%s", line.second.label);
    }
  }
  Serial.println();
  enter(net::hasCredentials() ? Screen::Connecting : Screen::Portal);
}

void runChecklist(bool tap, int x, int y) {
  if (tap) {
    // Any touch means somebody is there, so stop the automatic start.
    if (countingDown) {
      countingDown = false;
      display::drawStartButton(-1);
    }
    if (display::kStartButton.contains(x, y)) return leaveChecklist();
    if (display::kWifiButton.contains(x, y)) return enter(Screen::Portal);
    if (display::kFlipButton.contains(x, y)) {
      settings::setFlipped(!settings::flipped());
      display::applyRotation();
      display::drawChecklist(-1);
      return;
    }
    for (size_t i = 0; i < lines::kCount; ++i) {
      if (display::lineCell(i).contains(x, y)) {
        if (display::lineCheckbox(i).contains(x, y)) {
          chosenLine = i;
          return enter(Screen::Direction);
        }
        // Anywhere else on the field: all or nothing.
        lines::Line& line = lines::all[i];
        line.show = line.show == lines::Show::Off ? lines::Show::Both
                                                  : lines::Show::Off;
        Serial.printf("[main] line %s %s\n", line.number,
                      line.show == lines::Show::Off ? "off" : "on");
        display::drawLine(i);
        settings::saveLines();
      }
    }
  }
  if (!countingDown) {
    if (millis() - lastTap > kChecklistIdleMs) leaveChecklist();
    return;
  }
  const uint32_t elapsed = millis() - enteredAt;
  if (elapsed >= kAutoStartMs) return leaveChecklist();
  const int left = (kAutoStartMs - elapsed + 999) / 1000;
  if (left != lastSecond) {
    lastSecond = left;
    display::drawStartButton(left);
  }
}

void runDirection(bool tap, int x, int y) {
  if (millis() - lastTap > kChecklistIdleMs) return leaveChecklist();
  if (!tap) return;
  for (int i = 0; i < display::kChoiceCount; ++i) {
    if (!display::choiceButton(i).contains(x, y)) continue;
    lines::all[chosenLine].show = display::kChoices[i];
    settings::saveLines();
    return enter(Screen::Checklist);
  }
}

void runConnecting(bool tap, int x, int y) {
  if (net::connected() && clk::valid()) return enter(Screen::Board);
  if (tap && display::kChangeWifiButton.contains(x, y)) {
    return enter(Screen::Portal);
  }
  Status status = Status::Connecting;
  if (net::connected()) {
    status = Status::WaitingForTime;
  } else if (millis() - enteredAt > kSlowConnectMs) {
    status = Status::Failing;
  }
  if (status == shownStatus) return;
  shownStatus = status;
  switch (status) {
    case Status::WaitingForTime:
      display::drawMessage("Getting the time", "Connected to " + net::ssid(),
                           false);
      break;
    case Status::Failing:
      display::drawMessage("Can't reach Wi-Fi",
                           "Still trying: " + net::ssid(), true);
      break;
    default:
      display::drawMessage("Connecting", net::ssid(), false);
  }
}

void runPortal(bool tap, int x, int y) {
  if (!net::portalActive()) return enter(Screen::Connecting);
  const bool phone = net::portalHasPhone();
  if (phone) phoneSeenAt = millis();
  if (phone != shownPhone &&
      (phone || millis() - phoneSeenAt > kPhoneGraceMs)) {
    shownPhone = phone;
    Serial.printf("[main] phone %s\n", phone ? "joined" : "left");
    drawPortal();
  }
  const bool idle = !shownPhone && millis() - enteredAt > kPortalIdleMs &&
                    millis() - phoneSeenAt > kPortalIdleMs;
  const bool back = tap && display::kBackButton.contains(x, y);
  if ((back || idle) && net::hasCredentials()) {
    net::stopPortal();
    enter(Screen::Connecting);
  }
}

// Text for the bottom row if the data is outdated. Short outages are not
// shown, because the countdown goes on with the departures already loaded.
String boardProblem(time_t now) {
  const time_t updated = api::lastSuccess();
  if (updated == 0 || now - updated < kStaleSeconds) return "";
  return net::connected() ? "No new data, retrying" : "No Wi-Fi, retrying";
}

// Shown when there is nothing to list, for example on weeknights after 1 am.
String emptyBoardNotice(time_t now) {
  if (!lines::anyShown()) return "No lines selected";
  if (api::lastSuccess() == 0) return "Loading departures...";
  const time_t next = api::nextDeparture(now);
  if (next == 0) return "No departures soon";
  tm local;
  localtime_r(&next, &local);
  char text[24];
  strftime(text, sizeof(text), "Next departure %H:%M", &local);
  return text;
}

void runBoard(bool tap) {
  if (tap) return enter(Screen::Checklist);
  const tm local = clk::local();
  if (local.tm_sec == lastSecond) return;
  lastSecond = local.tm_sec;

  static api::Departure next[display::kBoardRows];
  const time_t now = time(nullptr);
  const size_t count = api::upcoming(next, display::kBoardRows, now);
  const String problem = boardProblem(now);

  String notice;
  if (count == 0 && problem.length() == 0) {
    notice = emptyBoardNotice(now);
  }

  int columnWidth = display::numberWidth("14");
  for (size_t i = 0; i < count; ++i) {
    columnWidth = max(columnWidth, display::numberWidth(next[i].line));
  }

  for (int row = 0; row < display::kBoardRows; ++row) {
    const bool last = row == display::kBoardRows - 1;
    String content;  // describes the row, to redraw it only when it changes
    if (last && problem.length() > 0) {
      content = "!" + problem;
      if (content != shownRows[row]) display::drawRowMessage(row, problem);
    } else if (row == 3 && notice.length() > 0) {
      content = "?" + notice;
      if (content != shownRows[row]) display::drawRowMessage(row, notice);
    } else if (row < static_cast<int>(count)) {
      const api::Departure& d = next[row];
      const int minutes = max<long>(0, (d.expected() - now) / 60);
      content = String(d.line) + "|" + d.destination + "|" + minutes + "|" +
                columnWidth + (d.live ? "" : "s");
      if (content != shownRows[row]) {
        display::drawDeparture(row, d.line, columnWidth, d.destination,
                               minutes, d.live);
      }
    } else if (shownRows[row].length() > 0) {
      display::drawEmptyRow(row);
    }
    shownRows[row] = content;
  }
}

// Holding the BOOT button erases Wi-Fi, lines and orientation.
void checkFactoryReset() {
  static uint32_t pressedAt = 0;
  if (digitalRead(kBootButton) == HIGH) {
    pressedAt = 0;
    return;
  }
  if (pressedAt == 0) pressedAt = millis();
  if (millis() - pressedAt < kResetHoldMs) return;
  Serial.println("[main] factory reset");
  settings::clear();
  net::forget();
  delay(500);
  ESP.restart();
}

// Last resort after a long outage: start over.
void restartIfStuck() {
  static uint32_t workingAt = 0;
  static time_t seenSuccess = 0;
  const time_t success = api::lastSuccess();
  const bool waiting = screen == Screen::Board || screen == Screen::Connecting;
  if (success != seenSuccess || !waiting) {
    seenSuccess = success;
    workingAt = millis();
  }
  if (millis() - workingAt < kRestartAfterMs) return;
  Serial.println("[main] no data for too long, restarting");
  delay(100);
  ESP.restart();
}

void logHealth() {
  static uint32_t last = 0;
  if (millis() - last < 30000) return;
  last = millis();
  const tm now = clk::local();
  Serial.printf("[main] uptime %lu s, %02d:%02d:%02d, heap %u (min %u), %d dBm\n",
                millis() / 1000, now.tm_hour, now.tm_min, now.tm_sec,
                ESP.getFreeHeap(), ESP.getMinFreeHeap(), WiFi.RSSI());
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  pinMode(kBootButton, INPUT_PULLUP);
  settings::begin();
  display::begin();
  backlight::begin();
  touch::begin();
  net::begin();
  clk::begin();
  api::begin();
  Serial.printf("[main] ready, saved Wi-Fi: %s, heap %u\n",
                net::hasCredentials() ? "yes" : "no", ESP.getFreeHeap());
  enter(Screen::Checklist);
}

void loop() {
  net::loop();
  int x = 0, y = 0;
  bool tap = touch::tapped(x, y);
  if (tap) {
    lastTap = millis();
    // At night the first touch only lights up the screen.
    if (backlight::dimmed()) tap = false;
  }
  backlight::update(screen != Screen::Portal && millis() - lastTap > kWakeMs);
  switch (screen) {
    case Screen::Checklist: runChecklist(tap, x, y); break;
    case Screen::Direction: runDirection(tap, x, y); break;
    case Screen::Connecting: runConnecting(tap, x, y); break;
    case Screen::Portal: runPortal(tap, x, y); break;
    case Screen::Board: runBoard(tap); break;
  }
  checkFactoryReset();
  restartIfStuck();
  logHealth();
  delay(10);
}
