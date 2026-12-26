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
#include "web_server.h"

ParkingManager parkingManager;
bool wifiJustConfigured = false;

namespace {

bool secretsWifiConfigured() {
  return WIFI_SSID[0] != '\0' && std::strcmp(WIFI_SSID, "CHANGE_ME") != 0;
}

bool trySecretsWifi(unsigned long timeoutMs) {
  if (!secretsWifiConfigured()) {
    return false;
  }

  Serial.printf("Trying WiFi from secrets.h: %s\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  const uint32_t startMs = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startMs < timeoutMs) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  Serial.println("secrets.h WiFi unavailable; opening setup portal...");
  WiFi.disconnect(true);
  delay(100);
  return false;
}

}  // namespace

void connectWifi() {
  showBootStatus("Connecting WiFi...");

  // WiFiManager's captive portal binds port 80 and does not release it cleanly on
  // ESP32. After a portal session, reboot so AsyncWebServer can bind successfully.
  wifiJustConfigured = false;

  WiFiManager wifiManager;
  wifiManager.setConfigPortalBlocking(true);
  wifiManager.setConnectTimeout(20);
  wifiManager.setConnectRetries(2);
  wifiManager.setCaptivePortalEnable(true);
  wifiManager.setTitle("PerfectPark WiFi Setup");
  wifiManager.setSaveConfigCallback([]() { wifiJustConfigured = true; });

  if (!trySecretsWifi(20000)) {
    if (!secretsWifiConfigured()) {
      Serial.println("No secrets.h WiFi configured; captive portal if needed...");
    }

    Serial.println("Starting WiFiManager portal if needed...");
    showWifiSetupInstructions();
    if (!wifiManager.autoConnect(WIFI_PORTAL_NAME)) {
      Serial.println("WiFi connection failed, restarting...");
      delay(2000);
      ESP.restart();
    }

    if (wifiJustConfigured) {
      Serial.println("WiFi saved; restarting so the web server can bind port 80...");
      delay(500);
      ESP.restart();
    }
  }

  Serial.print("Connected to WiFi: ");
  Serial.println(WiFi.SSID());
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
  showWifiConnected(WiFi.SSID().c_str(), WiFi.localIP());
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("PerfectPark v1 starting");
  parkSettingsBegin();
  beginDisplay();

  parkingManager.begin();
  connectWifi();
  startWebServer(parkingManager);
  beginOtaUpdates();

  Serial.printf("Monitoring %u parking spot(s)\n", parkingManager.spotCount());
  Serial.printf("Detect range: %.1f ft, park target: ~%.1f ft\n", cmToFeet(DETECT_CM),
                cmToFeet((PARKED_MIN_CM + PARKED_MAX_CM) / 2.0f));
}

void loop() {
  serviceOtaUpdates();
  serviceDistanceDisplayFlash();
  parkingManager.update();

  float distanceFt = -1.0f;
  bool valid = false;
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
  updateDistanceDisplay(distanceFt, valid, parkSettingsMinFt(), parkSettingsMaxFt());
}
