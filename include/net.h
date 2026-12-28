#pragma once

#include <Arduino.h>

// Wi-Fi connection, plus the setup network used to enter credentials.
namespace net {

void begin();
void loop();

bool hasCredentials();
bool connected();
String ssid();

// Connects again from scratch, for when Wi-Fi is up but no data gets through.
// Safe to call from another task.
void requestReconnect();

void startPortal();
void stopPortal();
bool portalActive();
const char* portalSsid();
const char* portalPassword();
const char* portalAddress();
bool portalHasPhone();

// Erases the saved Wi-Fi.
void forget();

}  // namespace net
