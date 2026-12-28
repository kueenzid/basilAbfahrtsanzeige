#include "clock.h"

#include <Arduino.h>

namespace clk {

void begin() {
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "ch.pool.ntp.org",
               "pool.ntp.org", "time.cloudflare.com");
}

bool valid() { return time(nullptr) > 1700000000; }

tm local() {
  const time_t now = time(nullptr);
  tm result;
  localtime_r(&now, &result);
  return result;
}

}  // namespace clk
