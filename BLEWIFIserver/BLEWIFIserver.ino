
#include "soc/soc.h"                  // disable brownour problem, 
#include "soc/rtc_cntl_reg.h"         //  disable brownout problem
#include "HardwareSerial.h"           //  header file for serial communication
#include "ConfigFile.h"
#include "ImageUpload.h"
#include "BleInit.h"
#include "WiFiUtils.h"
#include "CameraConfig.h"

HardwareSerial mySerial(2);
//#define RX_PIN 13
//#define TX_PIN 12

void setup() {
  mySerial.begin(9600, SERIAL_8N1, 13, 12);
  Serial.begin(115200);
  
  //initalize Little FS to store the image
  initLittleFS();
  
  // Turn-off the 'brownout detector'
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  // Initialize camera
  initCamera();

  // Initialize on-board LED
  pinMode(ONBOADLED, OUTPUT);
  digitalWrite(ONBOADLED, LOW);

  //Initialize BLE_Server
  startBLE();
  delay(50);
  Serial.println("Free Heap before processing: " + String(ESP.getFreeHeap()));
  //ESP.getFreeHeap();
}

void loop() {
  static DataCallbacks dataCallbacks(pServer);
  /*
  if (!oldDeviceConnected && deviceConnected) {
    //new device is connected
  }

  if (oldDeviceConnected && !deviceConnected) {
    //old device is connected
  }*/

  //oldDeviceConnected = deviceConnected;

  if (captureRequested) {
    captureRequested = false;
    if (CheckWiFiCreds()) {
      // Stop BLE
      stopBLE();
      //Serial.println("Free Heap before connecting Wifi: " + String(ESP.getFreeHeap()));
      ESP.getFreeHeap();
      // Start Wi-Fi
      startWiFi();

      WiFi.setSleep(false);                                                   // Disable Wi-Fi sleep
      WiFi.setTxPower(WIFI_POWER_19_5dBm);                                    // Maximize Wi-Fi 
      delay(100);

      if (WiFi_Connected){
        // Capture and Send Image
        captureSave_photo();
        delay(50);
  
        Serial.print("Uploading Photo... ");
        sendImageToServer();
      }
      
      stopWiFi();                                                             // Stop Wi-Fi
      //Serial.println("Free Heap after disconnecting Wifi: " + String(ESP.getFreeHeap())); 
      if(ESP.getFreeHeap() <= Heap_Threshold){
        ESP.restart();
      }                                                                   
      delay(100);
      startBLE();                                                             // Restart BLE
    }
  }

  if (deviceConnected && pinVerified) {                                        
    if (mySerial.available()) {                                               //This condition checks if any json data is received through serial communication
      String receivedData = mySerial.readStringUntil('\n');
      Serial.println(receivedData);

      dataCallbacks.setLastReceivedData(receivedData.c_str());
      dataCallbacks.updateCharacteristic(pDataCharacteristic);
      pDataCharacteristic->notify();
      ESP.getFreeHeap();
    }
  }
  // Add a delay to reduce CPU usage
  delay(10);
}
