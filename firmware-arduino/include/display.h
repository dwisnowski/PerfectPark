#pragma once

#include <IPAddress.h>

void beginDisplay();
void showBootStatus(const char *message);
void showWifiSetupInstructions();
void showWifiConnected(const char *ssid, const IPAddress &ip);
