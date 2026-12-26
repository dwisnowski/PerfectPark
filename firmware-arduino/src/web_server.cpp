#include "web_server.h"

#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <WiFi.h>

#include "ota_update.h"
#include "park_settings.h"

namespace {

AsyncWebServer server(80);
ParkingManager *managerRef = nullptr;

String buildStatusJson() {
  JsonDocument doc;
  doc["device"] = "PerfectPark";
  doc["version"] = "1.0.0";
  doc["spot_count"] = managerRef ? managerRef->spotCount() : 0;
  doc["detect_ft"] = cmToFeet(DETECT_CM);
  doc["park_min_ft"] = parkSettingsMinFt();
  doc["park_max_ft"] = parkSettingsMaxFt();
  doc["park_target_ft"] = (parkSettingsMinFt() + parkSettingsMaxFt()) / 2.0f;
  doc["color_too_close"] = parkSettingsColorHex(parkSettingsColorTooClose());
  doc["color_park"] = parkSettingsColorHex(parkSettingsColorPark());
  doc["color_clear"] = parkSettingsColorHex(parkSettingsColorClear());
  doc["updated_at"] = millis();

  if (managerRef) {
    JsonArray spots = doc["spots"].to<JsonArray>();
    for (uint8_t i = 0; i < managerRef->spotCount(); ++i) {
      const SpotReading &reading = managerRef->reading(i);
      JsonObject spot = spots.add<JsonObject>();
      spot["id"] = reading.id;
      spot["label"] = reading.label;
      spot["state"] = spotStateToString(reading.state);
      spot["occupied"] = reading.occupied;
      spot["valid"] = reading.valid;
      if (reading.valid) {
        spot["distance_cm"] = reading.distanceCm;
        spot["distance_ft"] = reading.distanceFt;
      } else {
        spot["distance_cm"] = nullptr;
        spot["distance_ft"] = nullptr;
      }
      spot["updated_at"] = reading.updatedAtMs;
    }
  }

  String payload;
  serializeJson(doc, payload);
  return payload;
}

void handleApiStatus(AsyncWebServerRequest *request) {
  request->send(200, "application/json", buildStatusJson());
}

String buildSettingsJson() {
  JsonDocument doc;
  doc["park_min_ft"] = parkSettingsMinFt();
  doc["park_max_ft"] = parkSettingsMaxFt();
  doc["detect_ft"] = cmToFeet(DETECT_CM);
  doc["color_too_close"] = parkSettingsColorHex(parkSettingsColorTooClose());
  doc["color_park"] = parkSettingsColorHex(parkSettingsColorPark());
  doc["color_clear"] = parkSettingsColorHex(parkSettingsColorClear());
  String payload;
  serializeJson(doc, payload);
  return payload;
}

void handleApiSettingsGet(AsyncWebServerRequest *request) {
  request->send(200, "application/json", buildSettingsJson());
}

void handleApiSettingsPost(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index,
                           size_t total) {
  static String body;

  if (index == 0) {
    body = "";
    body.reserve(total);
  }

  for (size_t i = 0; i < len; ++i) {
    body += static_cast<char>(data[i]);
  }

  if (index + len < total) {
    return;
  }

  JsonDocument doc;
  const DeserializationError err = deserializeJson(doc, body);
  if (err) {
    request->send(400, "application/json", "{\"error\":\"invalid json\"}");
    return;
  }

  const bool hasMin = doc["park_min_ft"].is<float>() || doc["park_min_ft"].is<double>() ||
                      doc["park_min_ft"].is<int>();
  const bool hasMax = doc["park_max_ft"].is<float>() || doc["park_max_ft"].is<double>() ||
                      doc["park_max_ft"].is<int>();
  const bool hasTooClose = doc["color_too_close"].is<const char *>();
  const bool hasPark = doc["color_park"].is<const char *>();
  const bool hasClear = doc["color_clear"].is<const char *>();

  if (!hasMin && !hasMax && !hasTooClose && !hasPark && !hasClear) {
    request->send(400, "application/json", "{\"error\":\"no settings provided\"}");
    return;
  }
  if (hasMin != hasMax) {
    request->send(400, "application/json", "{\"error\":\"park_min_ft and park_max_ft required together\"}");
    return;
  }

  String error;
  if (hasMin && hasMax) {
    const float minFt = doc["park_min_ft"].as<float>();
    const float maxFt = doc["park_max_ft"].as<float>();
    if (!parkSettingsSet(minFt, maxFt, &error)) {
      JsonDocument errDoc;
      errDoc["error"] = error;
      String payload;
      serializeJson(errDoc, payload);
      request->send(400, "application/json", payload);
      return;
    }
  }

  if (hasTooClose || hasPark || hasClear) {
    uint32_t tooClose = parkSettingsColorTooClose();
    uint32_t park = parkSettingsColorPark();
    uint32_t clear = parkSettingsColorClear();
    if (hasTooClose &&
        !parkSettingsParseHex(doc["color_too_close"].as<const char *>(), &tooClose, &error)) {
      JsonDocument errDoc;
      errDoc["error"] = error;
      String payload;
      serializeJson(errDoc, payload);
      request->send(400, "application/json", payload);
      return;
    }
    if (hasPark && !parkSettingsParseHex(doc["color_park"].as<const char *>(), &park, &error)) {
      JsonDocument errDoc;
      errDoc["error"] = error;
      String payload;
      serializeJson(errDoc, payload);
      request->send(400, "application/json", payload);
      return;
    }
    if (hasClear && !parkSettingsParseHex(doc["color_clear"].as<const char *>(), &clear, &error)) {
      JsonDocument errDoc;
      errDoc["error"] = error;
      String payload;
      serializeJson(errDoc, payload);
      request->send(400, "application/json", payload);
      return;
    }
    parkSettingsSetColors(tooClose, park, clear, &error);
  }

  request->send(200, "application/json", buildSettingsJson());
}

void handleNotFound(AsyncWebServerRequest *request) {
  if (request->method() == HTTP_OPTIONS) {
    request->send(200);
    return;
  }

  if (LittleFS.exists("/index.html")) {
    request->send(LittleFS, "/index.html", "text/html");
    return;
  }

  request->send(404, "text/plain", "Not found");
}

}  // namespace

void startWebServer(ParkingManager &manager) {
  managerRef = &manager;

  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount failed");
  } else {
    Serial.println("LittleFS mounted");
  }

  server.on("/api/status", HTTP_GET, handleApiStatus);
  server.on("/api/settings", HTTP_GET, handleApiSettingsGet);
  server.on(
      "/api/settings", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
        handleApiSettingsPost(request, data, len, index, total);
      });
  registerOtaHttpRoutes(server);

  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html").setCacheControl("max-age=600");
  server.onNotFound(handleNotFound);

  server.begin();
  Serial.print("Web server running at http://");
  Serial.println(WiFi.localIP());
}
