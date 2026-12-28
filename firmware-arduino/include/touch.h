#pragma once

#include <Arduino.h>

struct TouchPoint {
  bool pressed;
  bool tapped;
  bool swipedLeft;
  bool swipedRight;
  int16_t x;
  int16_t y;
  int16_t startX;
  int16_t startY;
};

bool touchBegin();
void touchUpdate();
const TouchPoint &touchState();