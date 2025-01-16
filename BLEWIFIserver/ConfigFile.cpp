// config.cpp
#include "ConfigFile.h"

Preferences preferences;                    

bool captureRequested = false;              
bool WiFi_Connected = false;                
bool deviceConnected = false;
//bool oldDeviceConnected = false;
bool pinVerified = false;
std::string verifiedDeviceAddress;
std::string currentDeviceAddress;
const uint32_t Heap_Threshold = 90000;                  // Minimum value of heap threshold should be set around 80-70KBytes

const char* customPin = "1234";