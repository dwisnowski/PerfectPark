#include "park_settings.h"

#include <Preferences.h>

namespace {

Preferences prefs;
float minFt = PARK_ZONE_DEFAULT_MIN_FT;
float maxFt = PARK_ZONE_DEFAULT_MAX_FT;
uint32_t colorTooClose = PARK_COLOR_DEFAULT_TOO_CLOSE;
uint32_t colorPark = PARK_COLOR_DEFAULT_PARK;
uint32_t colorClear = PARK_COLOR_DEFAULT_CLEAR;
bool loaded = false;

bool validate(float minVal, float maxVal, String *errorOut) {
  if (minVal < PARK_ZONE_LIMIT_MIN_FT || minVal > PARK_ZONE_LIMIT_MAX_FT) {
    if (errorOut) {
      *errorOut = "park_min_ft out of range";
    }
    return false;
  }
  if (maxVal < PARK_ZONE_LIMIT_MIN_FT || maxVal > PARK_ZONE_LIMIT_MAX_FT) {
    if (errorOut) {
      *errorOut = "park_max_ft out of range";
    }
    return false;
  }
  if (maxVal - minVal < PARK_ZONE_MIN_GAP_FT) {
    if (errorOut) {
      *errorOut = "park zone too narrow";
    }
    return false;
  }
  return true;
}

uint32_t loadColor(const char *key, uint32_t fallback) {
  const uint32_t stored = prefs.getUInt(key, fallback);
  return stored & 0x00FFFFFF;
}

}  // namespace

void parkSettingsBegin() {
  if (loaded) {
    return;
  }

  prefs.begin("perfectpark", false);
  minFt = prefs.getFloat("park_min_ft", PARK_ZONE_DEFAULT_MIN_FT);
  maxFt = prefs.getFloat("park_max_ft", PARK_ZONE_DEFAULT_MAX_FT);
  if (!validate(minFt, maxFt, nullptr)) {
    minFt = PARK_ZONE_DEFAULT_MIN_FT;
    maxFt = PARK_ZONE_DEFAULT_MAX_FT;
    prefs.putFloat("park_min_ft", minFt);
    prefs.putFloat("park_max_ft", maxFt);
  }

  colorTooClose = loadColor("color_too_close", PARK_COLOR_DEFAULT_TOO_CLOSE);
  colorPark = loadColor("color_park", PARK_COLOR_DEFAULT_PARK);
  colorClear = loadColor("color_clear", PARK_COLOR_DEFAULT_CLEAR);
  loaded = true;
}

float parkSettingsMinFt() {
  return minFt;
}

float parkSettingsMaxFt() {
  return maxFt;
}

uint32_t parkSettingsColorTooClose() {
  return colorTooClose;
}

uint32_t parkSettingsColorPark() {
  return colorPark;
}

uint32_t parkSettingsColorClear() {
  return colorClear;
}

String parkSettingsColorHex(uint32_t rgb) {
  char buf[8];
  snprintf(buf, sizeof(buf), "#%06X", static_cast<unsigned>(rgb & 0x00FFFFFF));
  return String(buf);
}

bool parkSettingsParseHex(const String &hex, uint32_t *rgbOut, String *errorOut) {
  String value = hex;
  value.trim();
  if (value.startsWith("#")) {
    value.remove(0, 1);
  }
  if (value.length() != 6) {
    if (errorOut) {
      *errorOut = "color must be #RRGGBB";
    }
    return false;
  }

  char *end = nullptr;
  const unsigned long parsed = strtoul(value.c_str(), &end, 16);
  if (end == value.c_str() || *end != '\0') {
    if (errorOut) {
      *errorOut = "color must be #RRGGBB";
    }
    return false;
  }

  if (rgbOut) {
    *rgbOut = static_cast<uint32_t>(parsed) & 0x00FFFFFF;
  }
  return true;
}

bool parkSettingsSet(float newMinFt, float newMaxFt, String *errorOut) {
  if (!validate(newMinFt, newMaxFt, errorOut)) {
    return false;
  }

  minFt = newMinFt;
  maxFt = newMaxFt;
  prefs.putFloat("park_min_ft", minFt);
  prefs.putFloat("park_max_ft", maxFt);
  return true;
}

bool parkSettingsSetColors(uint32_t tooClose, uint32_t park, uint32_t clear, String *errorOut) {
  (void)errorOut;
  colorTooClose = tooClose & 0x00FFFFFF;
  colorPark = park & 0x00FFFFFF;
  colorClear = clear & 0x00FFFFFF;
  prefs.putUInt("color_too_close", colorTooClose);
  prefs.putUInt("color_park", colorPark);
  prefs.putUInt("color_clear", colorClear);
  return true;
}