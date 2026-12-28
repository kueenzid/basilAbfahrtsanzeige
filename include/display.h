#pragma once

#include <Arduino.h>

#include "lines.h"

namespace display {

struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

// Checklist
constexpr Rect kFlipButton{4, 188, 92, 48};
constexpr Rect kWifiButton{102, 188, 92, 48};
constexpr Rect kStartButton{200, 188, 116, 48};
// Connecting screen and setup screen
constexpr Rect kChangeWifiButton{70, 184, 180, 46};
constexpr Rect kBackButton{206, 196, 108, 40};

void begin();
void applyRotation();

Rect lineCell(size_t index);
// Touch area of the checkbox: the right part of the cell, larger than the box.
Rect lineCheckbox(size_t index);
void drawChecklist(int secondsLeft);
void drawLine(size_t index);
void drawStartButton(int secondsLeft);

// Direction menu of one line: a full-width button for every choice.
constexpr lines::Show kChoices[] = {lines::Show::Both, lines::Show::First,
                                    lines::Show::Second, lines::Show::Off};
constexpr int kChoiceCount = 4;
Rect choiceButton(int choice);
void drawDirectionMenu(const lines::Line& line);

void drawMessage(const String& title, const String& detail, bool error);
// Step 1: join the setup network. Step 2: open the setup page.
void drawPortalJoin(const char* ssid, const char* password, bool showBack);
void drawPortalOpen(const char* address, bool showBack);

// Departure board that looks like the VBZ LED displays.
constexpr int kBoardRows = 8;
void clearBoard();
int numberWidth(const char* line);
// columnWidth is the largest numberWidth() of all rows.
void drawDeparture(int row, const char* line, int columnWidth,
                   const char* destination, int minutes, bool live);
void drawEmptyRow(int row);
// Message in place of a row, e.g. for errors.
void drawRowMessage(int row, const String& text);

}  // namespace display
