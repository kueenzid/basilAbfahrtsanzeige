#pragma once

// Screen brightness: full by day, dimmed at night.
namespace backlight {

void begin();

// Call regularly. Dims during the night hours if `allowDim` is set.
void update(bool allowDim);
bool dimmed();

}  // namespace backlight
