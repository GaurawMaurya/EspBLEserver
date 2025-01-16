//WiFiUtils.h
#ifndef WIFISETUP_H
#define WIFISETUP_H

#include <WiFi.h>
#include "ConfigFile.h"

bool CheckWiFiCreds();
void startWiFi();
void stopWiFi();

#endif