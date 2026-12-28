#pragma once

// Settings that survive a power cut.
namespace settings {

void begin();
bool flipped();
void setFlipped(bool flipped);

// Stores which lines and directions are currently chosen.
void saveLines();

// Forgets everything stored here; takes effect after a restart.
void clear();

}  // namespace settings
