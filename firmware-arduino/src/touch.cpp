#include "touch.h"

#include <Wire.h>

#include "config.h"

namespace {

static TouchPoint gTouch;
static bool gWasPressed = false;
static uint32_t gPressMs = 0;
static int16_t gLastX = 0;
static int16_t gLastY = 0;

static bool i2cRead(uint8_t reg, uint8_t *data, size_t len) {
  for (int attempt = 0; attempt < 3; attempt++) {
    Wire.beginTransmission(TOUCH_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) {
      delay(2);
      continue;
    }
    size_t got = Wire.requestFrom(TOUCH_I2C_ADDR, static_cast<uint8_t>(len));
    if (got != len) {
      delay(2);
      continue;
    }
    for (size_t i = 0; i < len; i++) {
      data[i] = Wire.read();
    }
    return true;
  }
  return false;
}

}  // namespace

bool touchBegin() {
  pinMode(TOUCH_PIN_RST, OUTPUT);
  pinMode(TOUCH_PIN_INT, INPUT_PULLUP);

  Wire.begin(TOUCH_PIN_SDA, TOUCH_PIN_SCL);
  Wire.setClock(100000);

  digitalWrite(TOUCH_PIN_RST, LOW);
  delay(200);
  digitalWrite(TOUCH_PIN_RST, HIGH);
  delay(300);

  gTouch = {};
  return true;
}

void touchUpdate() {
  gTouch.tapped = false;
  gTouch.swipedLeft = false;
  gTouch.swipedRight = false;

  uint8_t data[14] = {0};
  bool ok = i2cRead(TOUCH_REG_DATA, data, 14);
  uint8_t points = ok ? data[1] : 0;
  bool pressed = points > 0 && points <= 5;

  int16_t x = gLastX;
  int16_t y = gLastY;
  if (pressed) {
    uint16_t rawX = (static_cast<uint16_t>(data[2] & 0x0F) << 8) | data[3];
    uint16_t rawY = (static_cast<uint16_t>(data[4] & 0x0F) << 8) | data[5];
    x = static_cast<int16_t>(LCD_WIDTH - 1 - rawX);
    y = static_cast<int16_t>(rawY);
    if (x < 0) {
      x = 0;
    }
    if (y < 0) {
      y = 0;
    }
    if (x >= LCD_WIDTH) {
      x = LCD_WIDTH - 1;
    }
    if (y >= LCD_HEIGHT) {
      y = LCD_HEIGHT - 1;
    }
    gLastX = x;
    gLastY = y;
  }

  if (pressed && !gWasPressed) {
    gPressMs = millis();
    gTouch.startX = x;
    gTouch.startY = y;
  }

  if (!pressed && gWasPressed) {
    int16_t dx = gLastX - gTouch.startX;
    int16_t dy = gLastY - gTouch.startY;
    uint32_t held = millis() - gPressMs;
    if (abs(dx) > 36 && abs(dx) > abs(dy) && held < 800) {
      if (dx < 0) {
        gTouch.swipedLeft = true;
      } else {
        gTouch.swipedRight = true;
      }
    } else if (abs(dx) < 18 && abs(dy) < 18 && held < 500) {
      gTouch.tapped = true;
    }
  }

  gWasPressed = pressed;
  gTouch.pressed = pressed;
  gTouch.x = gLastX;
  gTouch.y = gLastY;
}

const TouchPoint &touchState() {
  return gTouch;
}