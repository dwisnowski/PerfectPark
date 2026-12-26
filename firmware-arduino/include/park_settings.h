#pragma once

#include <Arduino.h>

constexpr float PARK_ZONE_DEFAULT_MIN_FT = 2.0f;
constexpr float PARK_ZONE_DEFAULT_MAX_FT = 3.0f;
constexpr float PARK_ZONE_LIMIT_MIN_FT = 0.5f;
constexpr float PARK_ZONE_LIMIT_MAX_FT = 7.0f;
constexpr float PARK_ZONE_MIN_GAP_FT = 0.2f;

void parkSettingsBegin();
float parkSettingsMinFt();
float parkSettingsMaxFt();
bool parkSettingsSet(float minFt, float maxFt, String *errorOut = nullptr);