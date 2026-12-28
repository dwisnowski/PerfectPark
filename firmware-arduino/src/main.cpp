#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>

#include <cstring>

#include "config.h"
#include "display.h"
#include "secrets.h"
#include "ota_update.h"
#include "park_settings.h"
#include "parking_manager.h"
#include "touch.h"
#include "web_server.h"

ParkingManager parkingManager;
bool wifiJustConfigured = false;

namespace {

enum class DisplayMode : uint8_t { Main, WifiSetup };

WiFiManager wifiManager;
DisplayMode displayMode = DisplayMode::Main;
bool configPortalRunning = false;

#ifndef WIFI_SSID_2
#define WIFI_SSID_2 ""
#endif
#ifndef WIFI_PASS_2
#define WIFI_PASS_2 ""
#endif
#ifndef WIFI_SSID_3
#define WIFI_SSID_3 ""
#endif
#ifndef WIFI_PASS_3
#define WIFI_PASS_3 ""
#endif

struct WifiCredential {
  const char *ssid;
  const char *pass;
};

bool isUsableWifiSsid(const char *ssid) {
  return ssid != nullptr && ssid[0] != '\0' && std::strcmp(ssid, "CHANGE_ME") != 0;
}

bool secretsWifiConfigured() {
  return isUsableWifiSsid(WIFI_SSID) || isUsableWifiSsid(WIFI_SSID_2) ||
         isUsableWifiSsid(WIFI_SSID_3);
}

bool isWifiConnected() {
  return WiFi.status() == WL_CONNECTED;
}

bool tryOneWifi(const char *ssid, const char *pass, unsigned long timeoutMs) {
  WiFi.disconnect(true);
  delay(100);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);

  const uint32_t startMs = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startMs < timeoutMs) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  Serial.printf("Could not join \"%s\".\n", ssid);
  WiFi.disconnect(true);
  delay(100);
  return false;
}

bool trySecretsWifi(unsigned long timeoutMsPerNetwork) {
  const WifiCredential credentials[] = {
      {WIFI_SSID, WIFI_PASS},
      {WIFI_SSID_2, WIFI_PASS_2},
      {WIFI_SSID_3, WIFI_PASS_3},
  };

  if (!secretsWifiConfigured()) {
    return false;
  }

  for (const WifiCredential &cred : credentials) {
    if (!isUsableWifiSsid(cred.ssid)) {
      continue;
    }
    Serial.printf("Trying WiFi from secrets.h: %s\n", cred.ssid);
    if (tryOneWifi(cred.ssid, cred.pass, timeoutMsPerNetwork)) {
      return true;
    }
  }

  Serial.println("No secrets.h networks available.");
  return false;
}

void configureWifiManager() {
  wifiJustConfigured = false;
  wifiManager.setConfigPortalBlocking(false);
  wifiManager.setConnectTimeout(20);
  wifiManager.setConnectRetries(2);
  wifiManager.setCaptivePortalEnable(true);
  wifiManager.setTitle("PerfectPark WiFi Setup");
  wifiManager.setConfigPortalTimeout(0);
  wifiManager.setSaveConfigCallback([]() { wifiJustConfigured = true; });
}

void showMainParkingUi() {
  displayMode = DisplayMode::Main;
  requestDistanceDisplayRedraw();
}

void beginWifiSetupPortal() {
  if (configPortalRunning) {
    return;
  }

  Serial.println("Opening WiFi setup portal...");
  displayMode = DisplayMode::WifiSetup;
  showWifiSetupInstructions();
  wifiManager.startConfigPortal(WIFI_PORTAL_NAME);
  configPortalRunning = true;
}

void endWifiSetupPortal() {
  if (!configPortalRunning) {
    return;
  }

  Serial.println("Closing WiFi setup portal.");
  wifiManager.stopConfigPortal();
  configPortalRunning = false;
  showMainParkingUi();
}

void toggleWifiSetup() {
  if (isWifiConnected()) {
    return;
  }

  if (displayMode == DisplayMode::WifiSetup) {
    endWifiSetupPortal();
  } else {
    beginWifiSetupPortal();
  }
}

void handleSavedWifiRestart() {
  if (!wifiJustConfigured) {
    return;
  }

  Serial.println("WiFi saved; restarting so the web server can bind port 80...");
  delay(500);
  ESP.restart();
}

float nearestSpotDistanceFt(bool &valid) {
  float distanceFt = -1.0f;
  valid = false;
  for (uint8_t i = 0; i < parkingManager.spotCount(); ++i) {
    const SpotReading &reading = parkingManager.reading(i);
    if (!reading.valid) {
      continue;
    }
    if (!valid || reading.distanceFt < distanceFt) {
      distanceFt = reading.distanceFt;
      valid = true;
    }
  }
  return distanceFt;
}

void updateMainDisplay() {
  bool valid = false;
  const float distanceFt = nearestSpotDistanceFt(valid);
  const bool showNoWifi = !isWifiConnected();
  updateDistanceDisplay(distanceFt, valid, parkSettingsMinFt(), parkSettingsMaxFt(), showNoWifi);
}

}  // namespace

void connectWifi() {
  showBootStatus("Connecting WiFi...");
  configureWifiManager();

  if (trySecretsWifi(20000)) {
    Serial.print("Connected to WiFi: ");
    Serial.println(WiFi.SSID());
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    showMainParkingUi();
    return;
  }

  if (!secretsWifiConfigured()) {
    Serial.println("No secrets.h WiFi configured.");
  }

  Serial.println("Parking UI active without WiFi. Tap the screen for WiFi setup.");
  showMainParkingUi();
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("PerfectPark v1 starting");
  parkSettingsBegin();
  beginDisplay();
  touchBegin();

  parkingManager.begin();
  connectWifi();

  if (isWifiConnected()) {
    startWebServer(parkingManager);
    beginOtaUpdates();
  }

  Serial.printf("Monitoring %u parking spot(s)\n", parkingManager.spotCount());
  Serial.printf("Detect range: %.1f ft, park target: ~%.1f ft\n", cmToFeet(DETECT_CM),
                cmToFeet((PARKED_MIN_CM + PARKED_MAX_CM) / 2.0f));
}

void loop() {
  touchUpdate();
  if (touchState().tapped) {
    toggleWifiSetup();
  }

  if (configPortalRunning) {
    const bool connected = wifiManager.process();
    if (connected || wifiJustConfigured) {
      handleSavedWifiRestart();
    }
  }

  serviceOtaUpdates();
  serviceDistanceDisplayFlash();
  parkingManager.update();

  if (displayMode == DisplayMode::Main) {
    updateMainDisplay();
  }
}