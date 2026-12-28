#pragma once

#include <IPAddress.h>

void beginDisplay();
void showBootStatus(const char *message);
void showWifiSetupInstructions();
void showWifiConnected(const char *ssid, const IPAddress &ip);
void updateDistanceDisplay(float distanceFt, bool valid, float parkMinFt, float parkMaxFt,
                           bool showNoWifiControl = false);
void requestDistanceDisplayRedraw();
void serviceDistanceDisplayFlash();
