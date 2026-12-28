#pragma once

#include <time.h>

// Time from NTP, shown in Europe/Zurich.
namespace clk {

void begin();
bool valid();
tm local();

}  // namespace clk
