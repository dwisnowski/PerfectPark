#pragma once

#include <Arduino.h>

constexpr float PARK_ZONE_DEFAULT_MIN_FT = 2.0f;
constexpr float PARK_ZONE_DEFAULT_MAX_FT = 3.0f;
constexpr float PARK_ZONE_LIMIT_MIN_FT = 0.5f;
constexpr float PARK_ZONE_LIMIT_MAX_FT = 7.0f;
constexpr float PARK_ZONE_MIN_GAP_FT = 0.2f;

constexpr uint32_t PARK_COLOR_DEFAULT_TOO_CLOSE = 0xD21818;
constexpr uint32_t PARK_COLOR_DEFAULT_PARK = 0xD21818;
constexpr uint32_t PARK_COLOR_DEFAULT_CLEAR = 0x00B446;

void parkSettingsBegin();
float parkSettingsMinFt();
float parkSettingsMaxFt();
uint32_t parkSettingsColorTooClose();
uint32_t parkSettingsColorPark();
uint32_t parkSettingsColorClear();
String parkSettingsColorHex(uint32_t rgb);
bool parkSettingsSet(float minFt, float maxFt, String *errorOut = nullptr);
bool parkSettingsSetColors(uint32_t tooClose, uint32_t park, uint32_t clear, String *errorOut = nullptr);
bool parkSettingsParseHex(const String &hex, uint32_t *rgbOut, String *errorOut = nullptr);