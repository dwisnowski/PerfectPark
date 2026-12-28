#include "display.h"

#include <Arduino_GFX_Library.h>

#include "config.h"
#include "park_settings.h"

namespace {

// Waveshare ESP32-S3-Touch-LCD-1.47 (JD9853). Same pins/init as the CSI radar firmware.
constexpr int LCD_PIN_DC = 45;
constexpr int LCD_PIN_CS = 21;
constexpr int LCD_PIN_SCK = 38;
constexpr int LCD_PIN_MOSI = 39;
constexpr int LCD_PIN_RST = 40;
constexpr int LCD_PIN_BL = 46;
constexpr int LCD_COL_OFFSET = 34;
constexpr int LCD_ROW_OFFSET = 0;

constexpr uint16_t BACKGROUND_COLOR = RGB565_BLACK;
constexpr uint16_t HEADING_COLOR = RGB565(69, 194, 255);
constexpr uint16_t ACCENT_COLOR = RGB565(255, 196, 61);
constexpr uint16_t SUCCESS_COLOR = RGB565(80, 220, 120);

Arduino_DataBus *displayBus =
    new Arduino_ESP32SPI(LCD_PIN_DC, LCD_PIN_CS, LCD_PIN_SCK, LCD_PIN_MOSI);
Arduino_GFX *display =
    new Arduino_ST7789(displayBus, LCD_PIN_RST, 0 /* rotation */, false /* IPS */,
                       LCD_WIDTH, LCD_HEIGHT, LCD_COL_OFFSET, LCD_ROW_OFFSET,
                       LCD_COL_OFFSET, LCD_ROW_OFFSET);
bool displayReady = false;

struct DistanceDisplayCache {
  float distanceFt = -1.0f;
  float parkMinFt = 2.0f;
  float parkMaxFt = 3.0f;
  bool valid = false;
  bool flashing = false;
  bool showNoWifiControl = false;
} distanceDisplayCache;

static uint16_t lastBackground = 0xFFFF;
static int lastTenths = -9999;
static bool lastValid = false;
static uint32_t lastFlashPhase = 999;
static uint32_t lastActiveRgb = 0xFFFFFFFF;
static uint16_t lastTextColor = 0xFFFF;
static bool lastShowNoWifiControl = false;

void resetDistanceDisplayCache() {
  lastBackground = 0xFFFF;
  lastTenths = -9999;
  lastValid = false;
  lastFlashPhase = 999;
  lastActiveRgb = 0xFFFFFFFF;
  lastTextColor = 0xFFFF;
  lastShowNoWifiControl = false;
}

void drawNoWifiControl(uint16_t textColor) {
  constexpr int16_t btnX = 20;
  constexpr int16_t btnY = 278;
  constexpr int16_t btnW = 132;
  constexpr int16_t btnH = 28;
  const uint16_t fill = RGB565(40, 40, 48);
  const uint16_t border = RGB565(255, 90, 90);
  const uint16_t labelColor = RGB565(255, 120, 120);

  display->fillRoundRect(btnX, btnY, btnW, btnH, 6, fill);
  display->drawRoundRect(btnX, btnY, btnW, btnH, 6, border);
  display->setCursor(btnX + 28, btnY + 8);
  display->setTextSize(1);
  display->setTextColor(labelColor);
  display->print("No WiFi");
  (void)textColor;
}

void lcdRegInit() {
  static const uint8_t init_operations[] = {
      BEGIN_WRITE,
      WRITE_COMMAND_8, 0x11,
      END_WRITE,
      DELAY, 120,

      BEGIN_WRITE,
      WRITE_C8_D16, 0xDF, 0x98, 0x53,
      WRITE_C8_D8, 0xB2, 0x23,

      WRITE_COMMAND_8, 0xB7,
      WRITE_BYTES, 4,
      0x00, 0x47, 0x00, 0x6F,

      WRITE_COMMAND_8, 0xBB,
      WRITE_BYTES, 6,
      0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,

      WRITE_C8_D16, 0xC0, 0x44, 0xA4,
      WRITE_C8_D8, 0xC1, 0x16,

      WRITE_COMMAND_8, 0xC3,
      WRITE_BYTES, 8,
      0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,

      WRITE_COMMAND_8, 0xC4,
      WRITE_BYTES, 12,
      0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,

      WRITE_COMMAND_8, 0xC8,
      WRITE_BYTES, 32,
      0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28,
      0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
      0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28,
      0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,

      WRITE_COMMAND_8, 0xD0,
      WRITE_BYTES, 5,
      0x04, 0x06, 0x6B, 0x0F, 0x00,

      WRITE_C8_D16, 0xD7, 0x00, 0x30,
      WRITE_C8_D8, 0xE6, 0x14,
      WRITE_C8_D8, 0xDE, 0x01,

      WRITE_COMMAND_8, 0xB7,
      WRITE_BYTES, 5,
      0x03, 0x13, 0xEF, 0x35, 0x35,

      WRITE_COMMAND_8, 0xC1,
      WRITE_BYTES, 3,
      0x14, 0x15, 0xC0,

      WRITE_C8_D16, 0xC2, 0x06, 0x3A,
      WRITE_C8_D16, 0xC4, 0x72, 0x12,
      WRITE_C8_D8, 0xBE, 0x00,
      WRITE_C8_D8, 0xDE, 0x02,

      WRITE_COMMAND_8, 0xE5,
      WRITE_BYTES, 3,
      0x00, 0x02, 0x00,

      WRITE_COMMAND_8, 0xE5,
      WRITE_BYTES, 3,
      0x01, 0x02, 0x00,

      WRITE_C8_D8, 0xDE, 0x00,
      WRITE_C8_D8, 0x35, 0x00,
      WRITE_C8_D8, 0x3A, 0x05,

      WRITE_COMMAND_8, 0x2A,
      WRITE_BYTES, 4,
      0x00, 0x22, 0x00, 0xCD,

      WRITE_COMMAND_8, 0x2B,
      WRITE_BYTES, 4,
      0x00, 0x00, 0x01, 0x3F,

      WRITE_C8_D8, 0xDE, 0x02,

      WRITE_COMMAND_8, 0xE5,
      WRITE_BYTES, 3,
      0x00, 0x02, 0x00,

      WRITE_C8_D8, 0xDE, 0x00,
      WRITE_C8_D8, 0x36, 0x00,
      WRITE_COMMAND_8, 0x21,
      END_WRITE,

      DELAY, 10,

      BEGIN_WRITE,
      WRITE_COMMAND_8, 0x29,
      END_WRITE};
  displayBus->batchOperation(init_operations, sizeof(init_operations));
}

void printLine(const char *text, int16_t y, uint8_t size = 1,
               uint16_t color = RGB565_WHITE) {
  display->setCursor(10, y);
  display->setTextColor(color);
  display->setTextSize(size);
  display->println(text);
}

void renderBootStatus(const char *message) {
  if (!displayReady) {
    return;
  }

  display->fillScreen(BACKGROUND_COLOR);
  printLine("PerfectPark", 24, 2, HEADING_COLOR);
  printLine(message, 140, 1, RGB565_WHITE);
}

}  // namespace

void beginDisplay() {
  pinMode(LCD_PIN_RST, OUTPUT);
  digitalWrite(LCD_PIN_RST, LOW);
  delay(20);
  digitalWrite(LCD_PIN_RST, HIGH);
  delay(20);

  if (!display->begin()) {
    Serial.println("LCD initialization failed");
    return;
  }

  lcdRegInit();
  display->setRotation(0);
  displayReady = true;
  display->fillScreen(BACKGROUND_COLOR);
  display->setTextWrap(false);

  ledcAttach(LCD_PIN_BL, 5000, 8);
  ledcWrite(LCD_PIN_BL, 220);

  showBootStatus("Starting...");
}

void showBootStatus(const char *message) {
  renderBootStatus(message);
}

void showWifiSetupInstructions() {
  if (!displayReady) {
    return;
  }

  display->fillScreen(BACKGROUND_COLOR);
  printLine("PerfectPark", 14, 2, HEADING_COLOR);
  printLine("WiFi Setup", 39, 2, RGB565_WHITE);
  display->drawFastHLine(10, 66, 152, HEADING_COLOR);

  printLine("1. Open WiFi settings", 82);
  printLine("   on your phone.", 98);

  printLine("2. Join this network:", 126);
  printLine("PerfectPark-Setup", 144, 1, ACCENT_COLOR);

  printLine("3. Follow the setup", 174);
  printLine("   page and enter your", 190);
  printLine("   home WiFi password.", 206);

  printLine("If no page appears,", 236);
  printLine("open 192.168.4.1", 252, 1, ACCENT_COLOR);

  printLine("Tap screen when done", 268, 1, ACCENT_COLOR);
  printLine("or for parking view.", 284, 1, ACCENT_COLOR);
}

void showWifiConnected(const char *ssid, const IPAddress &ip) {
  if (!displayReady) {
    return;
  }

  display->fillScreen(BACKGROUND_COLOR);
  printLine("PerfectPark", 18, 2, HEADING_COLOR);
  printLine("WiFi connected!", 58, 2, SUCCESS_COLOR);

  printLine("Network:", 102);
  printLine(ssid, 120, 1, RGB565_WHITE);

  printLine("Dashboard address:", 158);
  printLine(ip.toString().c_str(), 178, 2, ACCENT_COLOR);

  printLine("You can close WiFi", 224);
  printLine("settings now.", 240);
}

void serviceDistanceDisplayFlash() {
  if (!displayReady || !distanceDisplayCache.flashing) {
    return;
  }

  updateDistanceDisplay(distanceDisplayCache.distanceFt, distanceDisplayCache.valid,
                        distanceDisplayCache.parkMinFt, distanceDisplayCache.parkMaxFt);
}

uint16_t rgbTo565(uint32_t rgb) {
  const uint8_t r = static_cast<uint8_t>((rgb >> 16) & 0xFF);
  const uint8_t g = static_cast<uint8_t>((rgb >> 8) & 0xFF);
  const uint8_t b = static_cast<uint8_t>(rgb & 0xFF);
  return RGB565(r, g, b);
}

uint16_t contrastTextColor(uint32_t rgb) {
  const uint8_t r = static_cast<uint8_t>((rgb >> 16) & 0xFF);
  const uint8_t g = static_cast<uint8_t>((rgb >> 8) & 0xFF);
  const uint8_t b = static_cast<uint8_t>(rgb & 0xFF);
  const uint16_t luminance = static_cast<uint16_t>((r * 299 + g * 587 + b * 114) / 1000);
  return luminance > 150 ? RGB565_BLACK : RGB565_WHITE;
}

void requestDistanceDisplayRedraw() {
  resetDistanceDisplayCache();
}

void updateDistanceDisplay(float distanceFt, bool valid, float parkMinFt, float parkMaxFt,
                           bool showNoWifiControl) {
  if (!displayReady) {
    return;
  }

  const uint32_t colorClear = parkSettingsColorClear();
  const uint32_t colorPark = parkSettingsColorPark();
  const uint32_t colorTooClose = parkSettingsColorTooClose();

  uint16_t background = BACKGROUND_COLOR;
  uint16_t textColor = RGB565_WHITE;
  const char *label = "No reading";
  const bool flashing = valid && distanceFt < parkMinFt;
  uint32_t flashPhase = 0;
  uint32_t activeRgb = 0;

  distanceDisplayCache.distanceFt = distanceFt;
  distanceDisplayCache.parkMinFt = parkMinFt;
  distanceDisplayCache.parkMaxFt = parkMaxFt;
  distanceDisplayCache.valid = valid;
  distanceDisplayCache.flashing = flashing;
  distanceDisplayCache.showNoWifiControl = showNoWifiControl;

  if (valid) {
    if (distanceFt > parkMaxFt) {
      activeRgb = colorClear;
      background = rgbTo565(colorClear);
      textColor = contrastTextColor(colorClear);
      label = "Clear";
    } else if (distanceFt >= parkMinFt) {
      activeRgb = colorPark;
      background = rgbTo565(colorPark);
      textColor = contrastTextColor(colorPark);
      label = "Park zone";
    } else {
      flashPhase = millis() / DISPLAY_FLASH_HALF_PERIOD_MS;
      const bool flashOn = (flashPhase % 2) == 0;
      activeRgb = flashOn ? colorTooClose : 0;
      background = flashOn ? rgbTo565(colorTooClose) : RGB565_BLACK;
      textColor = flashOn ? contrastTextColor(colorTooClose) : RGB565_WHITE;
      label = "Too close";
    }
  }

  const int tenths = valid ? static_cast<int>(distanceFt * 10.0f + 0.5f) : -1;
  if (!flashing && background == lastBackground && tenths == lastTenths && valid == lastValid &&
      activeRgb == lastActiveRgb && textColor == lastTextColor &&
      showNoWifiControl == lastShowNoWifiControl) {
    return;
  }
  if (flashing && background == lastBackground && tenths == lastTenths && valid == lastValid &&
      flashPhase == lastFlashPhase && activeRgb == lastActiveRgb && textColor == lastTextColor &&
      showNoWifiControl == lastShowNoWifiControl) {
    return;
  }
  lastBackground = background;
  lastTenths = tenths;
  lastValid = valid;
  lastFlashPhase = flashPhase;
  lastActiveRgb = activeRgb;
  lastTextColor = textColor;
  lastShowNoWifiControl = showNoWifiControl;

  display->fillScreen(background);
  printLine("PerfectPark", 24, 2, textColor);
  printLine(label, 120, 2, textColor);
  if (valid) {
    char distanceText[16];
    snprintf(distanceText, sizeof(distanceText), "%.1f ft", distanceFt);
    printLine(distanceText, 170, 3, textColor);
  }
  if (showNoWifiControl) {
    drawNoWifiControl(textColor);
  }
}
