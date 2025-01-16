//BleInit.h
#ifndef BLEINIT_H
#define BLEINIT_H

#include <BLEDevice.h>                // header for BLE activation in the  device
#include <BLEUtils.h>
#include <BLEServer.h>                // Header file to activate esp device as BLE server
#include <BLE2902.h>                  // Header file which define a charateristic as descriptor which provides client option to control receive data notification or indiacator automatically or can disbale it.
#include "ConfigFile.h"
#include "HardwareSerial.h"           // header file used for serial communication with the other esp32 device

extern HardwareSerial mySerial;

#define SERVICE_UUID "48cd9553-a660-4fb4-a45a-1b67b8341118"     
#define PIN_CHARACTERISTIC_UUID "ca661493-19cb-4abe-a3d1-1e493b84c92c"            //characteristic to verify the pin
#define DATA_CHARACTERISTIC_UUID "3c867eae-7369-4417-99a5-1e984e09de73"           //characteristic which notifies the BLE client when data received thorugh serial wire 
#define CAPTURE_CHARACTERISTIC_UUID "e3f59166-ec1c-43ce-b79d-287033c50754"        //characteristic which receives command from the BLE client and sends acknowledgement 
#define WiFi_CHARACTERISTIC_UUID "c72f1e8b-3a4b-4c5e-b2f8-5e1cfa67903d"           //characteristic to receive and send  acknowledgement for wifi credentials

// BLE characteristics
BLEServer* pServer;
BLECharacteristic* pDataCharacteristic;
BLECharacteristic* pCaptureCharacteristic;
//BLECharacteristic* pWiFiCharacteristic;
BLECharacteristic* pPinCharacteristic;

class MyServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer, esp_ble_gatts_cb_param_t* param) {
    deviceConnected = true;
    currentDeviceAddress = std::string(BLEAddress(param->connect.remote_bda).toString().c_str());
    Serial.println("Device Connected");
    //Serial.print("Current Device Address: ");
    //Serial.println(currentDeviceAddress.c_str());
    //Serial.print("verified Device Address: ");
    //Serial.println(verifiedDeviceAddress.c_str());
    if (currentDeviceAddress == verifiedDeviceAddress) {
      pPinCharacteristic->setValue("Pin_Verified");
      pinVerified = true;
      mySerial.println("BLE_CONNECTED");      
      //Serial.println("Old device connected, Security Pin Verified");
    } else {
      pinVerified = false;
    }
  }
  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    Serial.println("Device Disconnected");
    mySerial.println("BLE_DISCONNECTED");
    pServer->startAdvertising();
  }
};

class PinCallbacks : public BLECharacteristicCallbacks {
  public:
  PinCallbacks(BLEServer* server)
    : pServer(server) {}
  void onWrite(BLECharacteristic* pCharacteristic) {
    std::string value = pCharacteristic->getValue().c_str();
    //Serial.print("Received PIN: ");
    //Serial.println(value.c_str());

    if (value == customPin) {
      //Serial.println("PIN verified successfully.");
      verifiedDeviceAddress = currentDeviceAddress;
      pinVerified = true;
      mySerial.println("BLE_CONNECTED");
      pCharacteristic->setValue("Pin_Verified");
    } else {
      //Serial.println("PIN verification failed.");
      pServer->getAdvertising()->start();
    }
    value = std::string();
  }
  private:
    BLEServer* pServer;
};

class DataCallbacks : public BLECharacteristicCallbacks {
  public:
  DataCallbacks(BLEServer* server)
    : pServer(server) {}

  void onRead(BLECharacteristic* pCharacteristic) {
    updateCharacteristic(pCharacteristic);
  }

  void updateCharacteristic(BLECharacteristic* pCharacteristic) {
    if (pinVerified) {
      pCharacteristic->setValue(lastReceivedData.c_str());
    } else {
      pCharacteristic->setValue("Please enter the correct PIN.");
    }
  }

  void setLastReceivedData(const std::string& data) {
    lastReceivedData = data;
  }

  private:
    BLEServer* pServer;
    std::string lastReceivedData;
};

class CaptureCallbacks : public BLECharacteristicCallbacks {  //THIS COMMAND INCLUDE CAPTURE FUNCTIONALITY
  public:
  CaptureCallbacks(BLEServer* server)
    : pServer(server) {}

  void onWrite(BLECharacteristic* pCharacteristic) {
    std::string value = pCharacteristic->getValue().c_str();
    Serial.print("Received Capture Command: ");
    Serial.println(value.c_str());

    if(pinVerified){
      if (value == "CAPTURE") {
        captureRequested = true;
      } else {
        mySerial.println(value.c_str());
      }
    }
    value = std::string();
  }
  private:
  BLEServer* pServer;
};

class WiFiCallbacks : public BLECharacteristicCallbacks {  //BLE characteristic Callback to handle Wifi ssid and password and upload them in flash memory, is any new data is received overwrite the previous ssid and password in the flash
  public:
  WiFiCallbacks(BLEServer* server)
    : pServer(server) {}
  void onWrite(BLECharacteristic* pCharacteristic) {
    // Retrieve the value written to the characteristic
    std::string value = pCharacteristic->getValue().c_str();

    DynamicJsonDocument doc(1024);                                     // Adjust size if needed // Create a DynamicJsonDocument to hold the parsed JSON data
    DeserializationError error = deserializeJson(doc, value.c_str());  // Deserialize the JSON data

    if (error) {  // Check for errors in deserialization
      Serial.print("deserializeJson() failed: ");
      Serial.println(error.f_str());
      return;
    }
    // Extract values from JSON
    const char* ssid = doc["ssid"];
    const char* password = doc["password"];

    // Print the extracted values (for debugging)
    /*Serial.print("SSID: ");
    Serial.println(ssid);
    Serial.print("Password: ");
    Serial.println(password);*/

    // save the ssid and password in the flash memory
    preferences.begin("Credentials", false);      // open a space in non volatile memory using the name credentials
    preferences.putString("ssid", ssid);          // save SSID name 
    preferences.putString("password", password);  // save Password
    preferences.end();                            // close the space in the flash memory

    pCharacteristic->setValue("SSID and Password received");  // Set the formatted message as the characteristic value

    // Clear memory
    value = std::string();
    doc.clear();
  }
  private:
  BLEServer* pServer;
};

void startBLE() {

  // Initialize BLE
  BLEDevice::init("Zenyor_device");                                       //initializes name to the BLE server
  pServer = BLEDevice::createServer();                                    //creates a BLE server using the above name 
  pServer->setCallbacks(new MyServerCallbacks());                         //creates a call back to advertise after disconnection
  BLEService* pService = pServer->createService(SERVICE_UUID);            //creats a server's service using mentioned UUID

  pPinCharacteristic = pService->createCharacteristic( //creates a PinCharacteristic using PIN UUID for pin verification
    PIN_CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_WRITE |  BLECharacteristic::PROPERTY_READ);// set the property to read and write pin
  pPinCharacteristic->setCallbacks(new PinCallbacks(pServer));            //creates a call back to verify pin after connecting to a device
  pPinCharacteristic->setValue("Enter security Pin");

  pDataCharacteristic = pService->createCharacteristic(
    DATA_CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  pDataCharacteristic->setCallbacks(new DataCallbacks(pServer));
  pDataCharacteristic->addDescriptor(new BLE2902());

  pCaptureCharacteristic = pService->createCharacteristic(
    CAPTURE_CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_READ);
  pCaptureCharacteristic->setCallbacks(new CaptureCallbacks(pServer));
  pCaptureCharacteristic->addDescriptor(new BLE2902());

  BLECharacteristic* pWiFiCharacteristic = pService->createCharacteristic(WiFi_CHARACTERISTIC_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_READ);
  pWiFiCharacteristic->setCallbacks(new WiFiCallbacks(pServer));
  pWiFiCharacteristic->setValue("Enter wifi ssid and password");

  pService->start();
  BLEAdvertising* pAdvertising = pServer->getAdvertising();
  pAdvertising->addServiceUUID(pService->getUUID());
  pAdvertising->start();
  Serial.println("BLE_Active");
  ESP.getFreeHeap();
}

void stopBLE() {
  BLEDevice::deinit();
  //Serial.println("BLE Server Stopped");
}
#endif