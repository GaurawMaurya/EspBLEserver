// config.h
#ifndef CONFIG_H
#define CONFIG_H

#include <ArduinoJson.h>              // used for json data
#include <Preferences.h>              // used to access flash memory for storing data

#define ONBOADLED 4

#define IMAGE_PATH "/photo.jpg"            // Path of the image in LittleFS

extern Preferences preferences;            //Defined name for preference used to open space in flash memory to store data

extern bool captureRequested;              //Flag to indicate if captured request is received form the BLE client
extern bool WiFi_Connected;                //Flag to indicate if WiFi is successfully connected using the wifi credentials

extern bool deviceConnected;
//extern bool oldDeviceConnected;
extern bool pinVerified;
extern std::string verifiedDeviceAddress;
extern std::string currentDeviceAddress;
extern const uint32_t Heap_Threshold;

extern const char* customPin;             //Defined pin for Connection Verification for BLE(pPinCharacteristic)

#endif