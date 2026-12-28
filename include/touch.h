#pragma once

namespace touch {

void begin();

// True once per press; x/y are screen pixels in the current orientation.
bool tapped(int& x, int& y);

}  // namespace touch
