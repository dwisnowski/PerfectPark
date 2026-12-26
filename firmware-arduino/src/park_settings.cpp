#include "park_settings.h"

#include <Preferences.h>

namespace {

Preferences prefs;
float minFt = PARK_ZONE_DEFAULT_MIN_FT;
float maxFt = PARK_ZONE_DEFAULT_MAX_FT;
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
  loaded = true;
}

float parkSettingsMinFt() {
  return minFt;
}

float parkSettingsMaxFt() {
  return maxFt;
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