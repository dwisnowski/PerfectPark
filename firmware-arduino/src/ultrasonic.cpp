#include "ultrasonic.h"

#include "config.h"
#include "display.h"

namespace {

// Divider Echo on this board is arriving around 0.3-0.4 V, below a digital HIGH.
constexpr int ECHO_ANALOG_THRESHOLD_MV = 150;

}  // namespace

UltrasonicSensor::UltrasonicSensor(uint8_t trigPin, uint8_t echoPin)
    : trigPin_(trigPin), echoPin_(echoPin) {}

void UltrasonicSensor::begin() {
  pinMode(trigPin_, OUTPUT);
  pinMode(echoPin_, INPUT);
  digitalWrite(trigPin_, LOW);
}

float UltrasonicSensor::median(float *values, uint8_t count) {
  for (uint8_t i = 1; i < count; ++i) {
    float key = values[i];
    int8_t j = static_cast<int8_t>(i) - 1;
    while (j >= 0 && values[j] > key) {
      values[j + 1] = values[j];
      --j;
    }
    values[j + 1] = key;
  }

  if (count % 2 == 0) {
    return (values[count / 2 - 1] + values[count / 2]) / 2.0f;
  }
  return values[count / 2];
}

void UltrasonicSensor::sendTrigger() {
  digitalWrite(trigPin_, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin_, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin_, LOW);
}

uint32_t UltrasonicSensor::readAnalogPulseUs() {
  sendTrigger();

  bool sawHigh = false;
  uint32_t highStartUs = 0;
  uint32_t highEndUs = 0;
  const uint32_t waitStart = micros();
  while (micros() - waitStart < SENSOR_TIMEOUT_US) {
    const int mv = analogReadMilliVolts(echoPin_);
    if (mv >= ECHO_ANALOG_THRESHOLD_MV) {
      if (!sawHigh) {
        sawHigh = true;
        highStartUs = micros();
      }
      highEndUs = micros();
    } else if (sawHigh) {
      break;
    }
    serviceDistanceDisplayFlash();
  }

  if (!sawHigh) {
    return 0;
  }
  return highEndUs - highStartUs;
}

float UltrasonicSensor::readSingleCm() {
  const uint32_t nowMs = millis();
  if (nowMs - lastReadMs_ < SENSOR_MIN_INTERVAL_MS) {
    const uint32_t untilMs = millis() + (SENSOR_MIN_INTERVAL_MS - (nowMs - lastReadMs_));
    while (static_cast<int32_t>(millis() - untilMs) < 0) {
      serviceDistanceDisplayFlash();
      delay(5);
    }
  }
  lastReadMs_ = millis();

  uint32_t durationUs = 0;
  if (!useAnalogEcho_) {
    sendTrigger();
    durationUs = pulseIn(echoPin_, HIGH, SENSOR_TIMEOUT_US);
    serviceDistanceDisplayFlash();
    if (durationUs == 0) {
      useAnalogEcho_ = true;
    }
  }
  if (durationUs == 0) {
    durationUs = readAnalogPulseUs();
    serviceDistanceDisplayFlash();
  }
  if (durationUs == 0) {
    return -1.0f;
  }

  // HC-SR04 timing: distance (cm) ~= duration (us) / 58
  const float distanceCm = static_cast<float>(durationUs) / 58.0f;
  if (distanceCm < 2.0f || distanceCm > 450.0f) {
    return -1.0f;
  }

  return distanceCm;
}

float UltrasonicSensor::readDistanceCm(uint8_t samples) {
  float values[SENSOR_SAMPLES];
  uint8_t validCount = 0;

  for (uint8_t i = 0; i < samples && i < SENSOR_SAMPLES; ++i) {
    const float reading = readSingleCm();
    if (reading > 0.0f) {
      values[validCount++] = reading;
    }
    serviceDistanceDisplayFlash();
    delay(10);
    serviceDistanceDisplayFlash();
  }

  if (validCount == 0) {
    return -1.0f;
  }

  return median(values, validCount);
}
