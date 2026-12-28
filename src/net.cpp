#include "net.h"

#include <WiFi.h>
#include <WiFiManager.h>

namespace {

constexpr uint32_t kRetryMs = 20000;
constexpr char kPortalSsid[] = "Tramli-Setup";
// Some Android phones ignore setup pages on private addresses.
constexpr char kPortalAddress[] = "4.3.2.1";

WiFiManager manager;
char portalPass[9];
bool inPortal = false;
bool wasConnected = false;
uint32_t lastAttempt = 0;
volatile bool reconnectRequested = false;

// Settings that help with weak reception.
void tuneRadio() {
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  // With several access points, use the strongest instead of the first found.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
}

void connect() {
  lastAttempt = millis();
  tuneRadio();
  if (net::hasCredentials()) WiFi.begin();
}

}  // namespace

namespace net {

void begin() {
  WiFi.setHostname("tramli");
  WiFi.mode(WIFI_STA);
  // New after every restart; only shown on the screen. Created after Wi-Fi is
  // on, because only then is esp_random() truly random.
  snprintf(portalPass, sizeof(portalPass), "%08u",
           static_cast<unsigned>(esp_random() % 100000000u));

  static std::vector<const char*> menu = {"wifi"};
  manager.setDebugOutput(false);
  manager.setTitle("Tramli");
  manager.setMenu(menu);
  manager.setConfigPortalBlocking(false);
  manager.setConnectTimeout(20);
  IPAddress address;
  address.fromString(kPortalAddress);
  manager.setAPStaticIPConfig(address, address, IPAddress(255, 255, 255, 0));

  connect();
}

void loop() {
  if (inPortal) {
    if (manager.process()) {
      Serial.println("[net] credentials saved");
      inPortal = false;
      WiFi.mode(WIFI_STA);
      WiFi.setAutoReconnect(true);
      tuneRadio();
    }
    return;
  }

  if (reconnectRequested) {
    reconnectRequested = false;
    Serial.println("[net] no data, reconnecting");
    WiFi.disconnect();
    connect();
    return;
  }

  const bool now = connected();
  if (now != wasConnected) {
    wasConnected = now;
    if (now) {
      Serial.printf("[net] connected, rssi %d dBm\n", WiFi.RSSI());
    } else {
      Serial.println("[net] connection lost");
      lastAttempt = millis();
    }
  }
  if (!now && hasCredentials() && millis() - lastAttempt > kRetryMs) {
    Serial.println("[net] retrying");
    WiFi.disconnect();
    connect();
  }
}

bool hasCredentials() { return manager.getWiFiIsSaved(); }
bool connected() { return WiFi.status() == WL_CONNECTED; }
String ssid() { return manager.getWiFiSSID(); }

void requestReconnect() { reconnectRequested = true; }

void startPortal() {
  // A pending connection attempt would block the network scan.
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  inPortal = true;
  manager.startConfigPortal(kPortalSsid, portalPass);
  Serial.printf("[net] setup network started, password %s\n",
                portalPass);
}

void stopPortal() {
  manager.stopConfigPortal();
  inPortal = false;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  connect();
  Serial.println("[net] setup network stopped");
}

bool portalActive() { return inPortal; }
const char* portalSsid() { return kPortalSsid; }
const char* portalPassword() { return portalPass; }
const char* portalAddress() { return kPortalAddress; }
bool portalHasPhone() { return inPortal && WiFi.softAPgetStationNum() > 0; }

void forget() { WiFi.disconnect(true, true); }

}  // namespace net
