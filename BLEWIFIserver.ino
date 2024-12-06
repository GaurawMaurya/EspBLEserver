//#include <Arduino.h>                // used for arduino based commands
#include <ArduinoJson.h>              // used to send and receive json data files
#include <WiFi.h>                     // header file for activating the wifi
#include <BLEDevice.h>                // header for BLE activation in the  device
#include <BLEUtils.h>
#include <BLEServer.h>                // Header file to activate esp device as BLE server
#include <BLE2902.h>                  // Header file which define a charateristic as descriptor which provides client option to control receive data notification or indiacator automatically or can disbale it.
#include "esp_camera.h"               //header file camera activation
#include "soc/soc.h"                  // disable brownour problem, i.e, when the device is getting low voltage it will not get reset or restart itself due to internal registers functionality
#include "soc/rtc_cntl_reg.h"         //disable brownout problem
#include <Preferences.h>              // used to store wifi ssid and password in the flash memory
#include "HardwareSerial.h"           // header file used for serial communication with the other esp32 device
#include "driver/rtc_io.h"
#include <LittleFS.h>                 //header file for file system which stores the captured image temporarily
#include <FS.h>
#include <Firebase_ESP_Client.h>      //header file which makes esp32 cam act as firebase client to read/write data 
#include <addons/TokenHelper.h>       //header file set token for firebase

#define SERVICE_UUID "48cd9553-a660-4fb4-a45a-1b67b8341118"     
#define PIN_CHARACTERISTIC_UUID "ca661493-19cb-4abe-a3d1-1e493b84c92c"            //characteristic to verify the pin
#define DATA_CHARACTERISTIC_UUID "3c867eae-7369-4417-99a5-1e984e09de73"           //characteristic which notifies the BLE client when data received thorugh serial wire 
#define CAPTURE_CHARACTERISTIC_UUID "e3f59166-ec1c-43ce-b79d-287033c50754"        //characteristic which receives command from the BLE client and sends acknowledgement 
#define WiFi_CHARACTERISTIC_UUID "c72f1e8b-3a4b-4c5e-b2f8-5e1cfa67903d"           //characteristic to receive and send  acknowledgement for wifi credentials

HardwareSerial mySerial(2);
// BLE characteristics
BLEServer* pServer;
BLECharacteristic* pDataCharacteristic;
BLECharacteristic* pCaptureCharacteristic;
BLECharacteristic* pWiFiCharacteristic;

bool deviceConnected = false;
bool oldDeviceConnected = false;
bool pinVerified = false;
std::string verifiedDeviceAddress;
std::string currentDeviceAddress;

Preferences preferences;                    //Custom name for preference header file which is called to open space in flash memory to store wifi creds and photoindex number

const char* customPin = "1234";             //Custom pin for pin verification
bool captureRequested = false;              //Flag raised if captured request is received form the BLE client
bool WiFi_Connected = false;                //Flag raised if WiFi is successfully connected using the wifi credentials

const char* ssid1 = "JollyBroadband";
const char* password1 = "12345678";

// Camera pin configuration
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

#define ONBOADLED 4
#define LED_PIN 2
//#define RX_PIN  4
//#define TX_PIN 2

//Firebase related defination
#define API_KEY "AIzaSyAF4XtRd1wDIgY588T4WcqlZvm2FCnYvFE"

// Enter Authorized Email and Password
#define USER_EMAIL "gauraw.kumar@laitkor.com"
#define USER_PASSWORD "Laitkor@123"

// Enter Firebase storage bucket ID
#define STORAGE_BUCKET_ID "esp32ecwid.appspot.com"          

#define IMAGE_PATH "/photo.jpg"                              //image path which is store in the esp32 cam after every capturing 
//#define BUCKET_PHOTO "/data/photo.jpg"

//Defination includes variable which stores cloud image uploading path and Firebase object of firebasedata, authentincation and configuration.
String cloud_Path;

FirebaseData fbdo;
FirebaseAuth authentication;
FirebaseConfig configuration;

void fcsUploadCallback(FCS_UploadStatusInfo info);

class MyServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer, esp_ble_gatts_cb_param_t* param) {
    deviceConnected = true;
    currentDeviceAddress = std::string(BLEAddress(param->connect.remote_bda).toString().c_str());

    if (currentDeviceAddress == verifiedDeviceAddress) {
      pinVerified = true;
    } else {
      pinVerified = false;
    }
  }
  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    Serial.println("Device connected.");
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
    Serial.print("Received PIN: ");
    Serial.println(value.c_str());

    if (value == customPin) {
      Serial.println("PIN verified successfully.");
      verifiedDeviceAddress = currentDeviceAddress;
      pinVerified = true;
      mySerial.println("BLE_CONNECTED");
    } else {
      Serial.println("PIN verification failed.");
      pServer->getAdvertising()->start();
    }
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

    if (value == "CAPTURE") {
      captureRequested = true;
    } else {
      mySerial.println(value.c_str());
    }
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
    Serial.print("SSID: ");
    Serial.println(ssid);
    Serial.print("Password: ");
    Serial.println(password);

    // save the ssid and password in the flash memory
    preferences.begin("Credentials", false);      // open a space in non volatile memory using the name credentials
    preferences.putString("ssid", ssid);          // save SSID name 
    preferences.putString("password", password);  // save Password
    preferences.end();                            // close the space in the flash memory

    pCharacteristic->setValue("SSID and Password received");  // Set the formatted message as the characteristic value
  }
  private:
  BLEServer* pServer;
};

void initLittleFS(){
  if (!LittleFS.begin(true)) {
    Serial.println("An Error has occurred while mounting LittleFS");
    LittleFS.format();
    if (!LittleFS.begin(true)) {
      Serial.println("Failed to initialize LittleFS after formatting");
      ESP.restart();
    }else{
      
    }
  }
  else {
    delay(500);
    Serial.println("LittleFS mounted successfully");
  }
}

String getFileNameWithIndex(){
  static uint8_t photoIndex = 0;

  preferences.begin("photo_index", false);                //open in writing mode
  
  // Load index from persistent storage
  if (!photoIndex) {
    photoIndex = preferences.getInt("photo_index", 0);
  }
  
  photoIndex++;  // Increment the index
  preferences.putInt("photo_index", photoIndex);  // Save new index to persistent storage
  preferences.end();
  
  return "/data/photo_" + String(photoIndex) + ".jpg";
}

void initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_UXGA;
    config.jpeg_quality = 10;
    config.fb_count = 1;
  } else {
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    ESP.restart();
  } 
}

bool CheckWiFiCreds() {                                                   // this function checks if the SSID and password is present in the flash memory or not
  preferences.begin("Credentials", true);                           // Open the preferences in read-only mode
  String ssid = preferences.getString("ssid", "");                  // Retrieve SSID, default is empty string if not found
  String password = preferences.getString("password", "");          // Retrieve Password, default is empty string if not found
  preferences.end();                                                // Close the preferences
  if (ssid.length() > 0 && password.length() > 0) {
    Serial.println("Stored SSID and Password found, disconnecting BLE");
    return true;
  } else {
    Serial.println("No stored SSID or Password found in flash memory.");
    return false;
  }
}

void startBLE() {

  // Initialize BLE
  BLEDevice::init("ESP32_CAM");                                           //initializes name to the BLE server
  pServer = BLEDevice::createServer();                                    //creates a BLE server using the above name 
  pServer->setCallbacks(new MyServerCallbacks());                         //creates a call back to advertise after disconnection
  BLEService* pService = pServer->createService(SERVICE_UUID);            //creats a server's service using mentioned UUID

  BLECharacteristic* pPinCharacteristic = pService->createCharacteristic( //creates a PinCharacteristic using PIN UUID for pin verification
    PIN_CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_WRITE |  BLECharacteristic::PROPERTY_READ);// set the property to read and write pin
  pPinCharacteristic->setCallbacks(new PinCallbacks(pServer));            //creates a call back to verify pin after connecting to a device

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
  Serial.println("BLE_Begin");
}

void stopBLE() {
  BLEDevice::deinit();
  Serial.println("BLE Server Stopped");
}

void startWiFi() {// This function checks and get Wifi creds from the flash and connects with wifi
  // Retrieve SSID and Password from flash memory
  preferences.begin("Credentials", true);                           // Open the preferences in read-only mode
  String ssid = preferences.getString("ssid", "");                  // Retrieve SSID, default is empty string if not found
  String password = preferences.getString("password", "");          // Retrieve Password, default is empty string if not found
  preferences.end();                                                // Close the preferences

  // Check if SSID and Password are available
  if (ssid.length() > 0 && password.length() > 0) {
    Serial.println("Attempting to connect to Wi-Fi...");
    // Print the extracted values (for debugging)
    Serial.print("SSID: ");
    Serial.println(ssid1);                                  //remove "1" later used for testing 
    Serial.print("Password: ");
    Serial.println(password1);                              //remove "1" later used for testing 
    WiFi.begin(ssid1, password1);                           //change ssid1 with ssid and password1 with password, used for testing 
    delay(50);
    unsigned long disconnect_interval = millis();
    while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.println("Connecting to WiFi...");
      if (millis() - disconnect_interval >= 10000) {  //try to connect to wifi within 10 sec
        break;
      }
    }
    if(WiFi.status() == WL_CONNECTED){
    Serial.println("Connected to WiFi!");
    WiFi_Connected = true;
    }else
      Serial.println("Network connection Failed");
  } else {
    Serial.println("No stored SSID or Password found in flash memory.");
    //Enter the new ssid and password from the flash
  }
  delay(50);
}

void stopWiFi() {//This function stops the Wifi after the image is successfully transferred to the cloud server
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  Serial.println("WiFi Stopped");
  WiFi_Connected = false;
}

// Capture Photo and Save it to File system
void captureSave_photo( void ) {
  // Dispose first pictures because of bad quality
  camera_fb_t* fb = NULL;
  // Skip first 3 frames (increase/decrease number as needed).
  for (int i = 0; i < 4; i++) {
    fb = esp_camera_fb_get();
    esp_camera_fb_return(fb);
    fb = NULL;
  }
    
  // Take a new photo
  fb = NULL;  
  fb = esp_camera_fb_get();  
  if(!fb) {
    Serial.println("Camera capture failed");
    delay(1000);
    ESP.restart();
  }  

  // Photo file name
  Serial.printf("Picture file name: %s\n", IMAGE_PATH);
  File file = LittleFS.open(IMAGE_PATH, FILE_WRITE);

  // Insert the data in the photo file
  if (!file) {
    Serial.println("Failed to open file in writing mode");
  }
  else {
    file.write(fb->buf, fb->len); // payload (image), payload length
    Serial.print("The picture has been saved in ");
    Serial.print(IMAGE_PATH);
    Serial.print(" - Size: ");
    Serial.print(fb->len);
    Serial.println(" bytes");
  }
  // Close the file
  file.close();
  esp_camera_fb_return(fb);
}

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

  configuration.api_key = API_KEY;
  authentication.user.email = USER_EMAIL;
  authentication.user.password = USER_PASSWORD;
  configuration.token_status_callback = tokenStatusCallback; 
  
  //used as refernce number for the  photo uploaded in the cloud
  preferences.begin("photo_data", false);

  int lastIndex = preferences.getInt("photo_index", 0);  // Get the last used index or default to 0
  preferences.end();
  delay(100);

  pinMode(LED_PIN, OUTPUT);
}

void loop() {
  static DataCallbacks dataCallbacks(pServer);

  if (!oldDeviceConnected && deviceConnected) {
    //Serial.println("Device connected.");
  }

  if (oldDeviceConnected && !deviceConnected) {
    //Serial.println("Device disconnected.");
    //mySerial.println("BLE_disconnected");
  }

  oldDeviceConnected = deviceConnected;

  if (captureRequested) {
    captureRequested = false;
    if (CheckWiFiCreds()) {
      // Stop BLE
      stopBLE();

      // Start Wi-Fi
      startWiFi();

      WiFi.setSleep(false);  // Disable Wi-Fi sleep
      WiFi.setTxPower(WIFI_POWER_19_5dBm);  // Maximize Wi-Fi 
      delay(100);

      if (WiFi_Connected){
        Firebase.begin(&configuration, &authentication);
        Firebase.reconnectWiFi(true);
        Serial.println("Firebase begin");

        // Capture and Send Image
        captureSave_photo();
        delay(200);
  
        String cloud_Path = getFileNameWithIndex();

        if (Firebase.ready()){
          Serial.print("Uploading Photo... ");
          if (Firebase.Storage.upload(&fbdo, STORAGE_BUCKET_ID, IMAGE_PATH, mem_storage_type_flash, cloud_Path, "image/jpeg", fcsUploadCallback)){
            Serial.printf("\nDownload URL: %s\n", fbdo.downloadURL().c_str());
          }
          else{
            Serial.println(fbdo.errorReason());
          }
        }
      }
      
      // Stop Wi-Fi
      stopWiFi();

      // Restart BLE
      startBLE();
    }
  }

  if (deviceConnected && pinVerified) {                           //This condition checks if any json data is received through serial communication  
    if (mySerial.available()) {
      String receivedData = mySerial.readStringUntil('\n');
      Serial.print("Received from Serial: ");
      Serial.println(receivedData);

      dataCallbacks.setLastReceivedData(receivedData.c_str());
      dataCallbacks.updateCharacteristic(pDataCharacteristic);
      pDataCharacteristic->notify();
    }
  }
  // Add a delay to reduce CPU usage
  delay(1000);
}

// The Firebase Storage upload callback function
void fcsUploadCallback(FCS_UploadStatusInfo info){
  if (info.status == firebase_fcs_upload_status_init){
    Serial.printf("Uploading file %s (%d) to %s\n", info.localFileName.c_str(), info.fileSize, info.remoteFileName.c_str());
  }
  else if (info.status == firebase_fcs_upload_status_upload){
    Serial.printf("Uploaded %d%s, Elapsed time %d ms\n", (int)info.progress, "%", info.elapsedTime);
  }
  else if (info.status == firebase_fcs_upload_status_complete){
    Serial.println("Upload completed\n");
    FileMetaInfo meta = fbdo.metaData();
    Serial.printf("Name: %s\n", meta.name.c_str());
    Serial.printf("Bucket: %s\n", meta.bucket.c_str());
    Serial.printf("contentType: %s\n", meta.contentType.c_str());
    Serial.printf("Size: %d\n", meta.size);
    Serial.printf("Generation: %lu\n", meta.generation);
    Serial.printf("Metageneration: %lu\n", meta.metageneration);
    Serial.printf("ETag: %s\n", meta.etag.c_str());
    Serial.printf("CRC32: %s\n", meta.crc32.c_str());
    Serial.printf("Tokens: %s\n", meta.downloadTokens.c_str());
    Serial.printf("Download URL: %s\n\n", fbdo.downloadURL().c_str());
    if(LittleFS.remove(IMAGE_PATH)){
      Serial.println("image removed from the storage to free memory");                         //if image is succesfully uploded in the cloud delete the image data from the local file system to free memory
    }
  }
  else if (info.status == firebase_fcs_upload_status_error){
    Serial.printf("Upload failed, %s\n", info.errorMsg.c_str());
  }
}

/*  
********The below code includes two addtion lib which are "esp_coexist.h" and "esp_bt.h" which were used to run BLE and wifi together and give priority to the wifi ********


//#include <Arduino.h>                // used to send and receive json data files
#include <ArduinoJson.h>            // used to send and receive json data files
#include <WiFi.h>                   // header file for activating the wifi
#include <BLEDevice.h>              // header for BLE activation in the  device
#include <BLEUtils.h>
#include <BLEServer.h>              // Header file to activate esp device as BLE server
#include <BLE2902.h>                // Header file which define a charateristic as descriptor which provides client option to control receive data notification or indiacator automatically or can disbale it.
#include "esp_camera.h"             //header file camera activation
#include "soc/soc.h"                // disable brownour problem, i.e, when the device is getting low voltage it will not get reset or restart itself due to internal registers functionality
#include "soc/rtc_cntl_reg.h"       //disable brownout problem
#include <Preferences.h>            // used to store wifi ssid and password in the flash memory
#include "HardwareSerial.h"         // header file used for serial communication with the other esp32 device
#include "driver/rtc_io.h"
#include <LittleFS.h>               //header file for file system which stores the captured image temporarily
#include <FS.h>
#include <Firebase_ESP_Client.h>    //header file which makes esp32 cam act as firebase client to read/write data 
#include <addons/TokenHelper.h>     //header file set token for firebase
#include "esp_coexist.h"
#include "esp_bt.h"

#define SERVICE_UUID "48cd9553-a660-4fb4-a45a-1b67b8341118"     
#define PIN_CHARACTERISTIC_UUID "ca661493-19cb-4abe-a3d1-1e493b84c92c"            //characteristic to verify the pin
#define DATA_CHARACTERISTIC_UUID "3c867eae-7369-4417-99a5-1e984e09de73"           //characteristic which notifies the BLE client when data received thorugh serial wire 
#define CAPTURE_CHARACTERISTIC_UUID "e3f59166-ec1c-43ce-b79d-287033c50754"        //characteristic which receives command from the BLE client and sends acknowledgement 
#define WiFi_CHARACTERISTIC_UUID "c72f1e8b-3a4b-4c5e-b2f8-5e1cfa67903d"           //characteristic to receive and send  acknowledgement for wifi credentials

HardwareSerial mySerial(2);
// BLE characteristics
BLEServer* pServer;
BLECharacteristic* pDataCharacteristic;
BLECharacteristic* pCaptureCharacteristic;
BLECharacteristic* pWiFiCharacteristic;

bool deviceConnected = false;
bool oldDeviceConnected = false;
bool pinVerified = false;
std::string verifiedDeviceAddress;
std::string currentDeviceAddress;

Preferences preferences;                    //CUSTOM name for preference header file which is called to open space in flash memory to store wifi creds and photoindex number

const char* customPin = "1234";             //Custom pin for pin verification
bool captureRequested = false;              //Flag raised if captured request is received form the BLE client
bool WiFi_Connected = false;                //Flag raised if WiFi is successfully connected using the wifi credentials

// Camera pin configuration
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

#define ONBOADLED 4
//#define LED_PIN 2
//#define RX_PIN  4
//#define TX_PIN 2

//Firebase related defination
#define API_KEY "AIzaSyAF4XtRd1wDIgY588T4WcqlZvm2FCnYvFE"

// ENter Authorized Email and Password
#define USER_EMAIL "gauraw.kumar@laitkor.com"
#define USER_PASSWORD "Laitkor@123"

// Enter Firebase storage bucket ID
#define STORAGE_BUCKET_ID "esp32ecwid.appspot.com"          

#define IMAGE_PATH "/photo.jpg"                              //image path which is store in the esp32 cam after every capturing 
//#define BUCKET_PHOTO "/data/photo.jpg"

//below defination includes variable which stores cloud image uploading path and Firebase custom defination for firebase data, authentincation and configuration.
String cloud_Path;

FirebaseData fbdo;
FirebaseAuth authentication;
FirebaseConfig configuration;

void fcsUploadCallback(FCS_UploadStatusInfo info);

class MyServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer, esp_ble_gatts_cb_param_t* param) {
    deviceConnected = true;
    currentDeviceAddress = std::string(BLEAddress(param->connect.remote_bda).toString().c_str());

    if (currentDeviceAddress == verifiedDeviceAddress) {
      pinVerified = true;
    } else {
      pinVerified = false;
    }
  }
  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    pServer->startAdvertising();
  }
};

class PinCallbacks : public BLECharacteristicCallbacks {
  public:
  PinCallbacks(BLEServer* server)
    : pServer(server) {}
  void onWrite(BLECharacteristic* pCharacteristic) {
    std::string value = pCharacteristic->getValue().c_str();
    Serial.print("Received PIN: ");
    Serial.println(value.c_str());

    if (value == customPin) {
      Serial.println("PIN verified successfully.");
      verifiedDeviceAddress = currentDeviceAddress;
      pinVerified = true;
      //mySerial.println("BLE_CONNECTED");
    } else {
      Serial.println("PIN verification failed.");
      pServer->getAdvertising()->start();
    }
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

    if (value == "CAPTURE") {
      captureRequested = true;
    } else {
      mySerial.println(value.c_str());
    }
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
    Serial.print("SSID: ");
    Serial.println(ssid);
    Serial.print("Password: ");
    Serial.println(password);

    // save the ssid and password in the flash memory
    preferences.begin("Credentials", false);      // open a space in non volatile memory using the name credentials
    preferences.putString("ssid", ssid);          // save SSID name
    preferences.putString("password", password);  // save Password
    preferences.end();                            // close the space in the flash memory

    pCharacteristic->setValue("SSID and Password received");  // Set the formatted message as the characteristic value
  }
  private:
  BLEServer* pServer;
};

void initLittleFS(){
  if (!LittleFS.begin(true)) {
    Serial.println("An Error has occurred while mounting LittleFS");
    LittleFS.format();
    if (!LittleFS.begin(true)) {
      Serial.println("Failed to initialize LittleFS after formatting");
      ESP.restart();
    }else{
      
    }
  }
  else {
    delay(500);
    Serial.println("LittleFS mounted successfully");
  }
}

String getFileNameWithIndex(){
  static int photoIndex = 0;

  preferences.begin("photo_index", false);
  
  // Load index from persistent storage
  if (!photoIndex) {
    photoIndex = preferences.getInt("photo_index", 0);
  }
  
  photoIndex++;  // Increment the index
  preferences.putInt("photo_index", photoIndex);  // Save new index to persistent storage
  preferences.end();
  
  return "/data/photo_" + String(photoIndex) + ".jpg";
}

void initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_UXGA;
    config.jpeg_quality = 10;
    config.fb_count = 1;
  } else {
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    ESP.restart();
  } 
}

bool CheckWiFiCreds() {// this function checks if the SSID and password is present in the flash memory or not
  preferences.begin("Credentials", true);                           // Open the preferences in read-only mode
  String ssid = preferences.getString("ssid", "");                  // Retrieve SSID, default is empty string if not found
  String password = preferences.getString("password", "");          // Retrieve Password, default is empty string if not found
  preferences.end();                                                // Close the preferences
  if (ssid.length() > 0 && password.length() > 0) {
    Serial.println("Stored SSID and Password found, disconnecting BLE");
    return true;
  } else {
    Serial.println("No stored SSID or Password found in flash memory.");
    return false;
  }
}

void startBLE() {

  // Initialize BLE
  BLEDevice::init("ESP32_CAM");
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());
  BLEService* pService = pServer->createService(SERVICE_UUID);

  BLECharacteristic* pPinCharacteristic = pService->createCharacteristic(
    PIN_CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_WRITE);
  pPinCharacteristic->setCallbacks(new PinCallbacks(pServer));

  pDataCharacteristic = pService->createCharacteristic(
    DATA_CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  pDataCharacteristic->setCallbacks(new DataCallbacks(pServer));
  pDataCharacteristic->addDescriptor(new BLE2902());

  pCaptureCharacteristic = pService->createCharacteristic(
    CAPTURE_CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ);
  pCaptureCharacteristic->setCallbacks(new CaptureCallbacks(pServer));
  pCaptureCharacteristic->addDescriptor(new BLE2902());

  BLECharacteristic* pWiFiCharacteristic = pService->createCharacteristic(WiFi_CHARACTERISTIC_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_READ);
  pWiFiCharacteristic->setCallbacks(new WiFiCallbacks(pServer));
  pWiFiCharacteristic->setValue("Enter wifi ssid and password");

  pService->start();
  BLEAdvertising* pAdvertising = pServer->getAdvertising();
  pAdvertising->addServiceUUID(pService->getUUID());
  pAdvertising->start();
  Serial.println("BLE_Begin");
}

void stopBLE() {
  BLEDevice::deinit();
  Serial.println("BLE Server Stopped");
}

void startWiFi() {// This function checks and get Wifi creds from the flash and connects with wifi
  // Retrieve SSID and Password from flash memory
  preferences.begin("Credentials", true);                          // Open the preferences in read-only mode
  String ssid = preferences.getString("ssid", "");          // Retrieve SSID, default is empty string if not found
  String password = preferences.getString("password", "");  // Retrieve Password, default is empty string if not found
  preferences.end();                                        // Close the preferences

  // Check if SSID and Password are available
  if (ssid.length() > 0 && password.length() > 0) {
    Serial.println("Attempting to connect to Wi-Fi...");
    // Print the extracted values (for debugging)
    Serial.print("SSID: ");
    Serial.println(ssid);
    Serial.print("Password: ");
    Serial.println(password);
    WiFi.begin(ssid, password);
    delay(50);
    unsigned long disconnect_interval = millis();
    while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.println("Connecting to WiFi...");
      if (millis() - disconnect_interval >= 10000) {  //try to connect to wifi within 10 sec
        break;
      }
    }
    if(WiFi.status() == WL_CONNECTED){
    Serial.println("Connected to WiFi!");
    WiFi_Connected = true;
    }else
      Serial.println("Network connection Failed");
  } else {
    Serial.println("No stored SSID or Password found in flash memory.");
    // Optionally: Enter a mode to receive new SSID and Password via BLE or other means
  }
  delay(50);
}

void stopWiFi() {//This function stops the Wifi after the image is successfully transferred to the cloud server
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  Serial.println("WiFi Stopped");
  WiFi_Connected = false;
}

// Capture Photo and Save it to SPIFFS
void captureSave_photo( void ) {
  // Dispose first pictures because of bad quality
  camera_fb_t* fb = NULL;
  // Skip first 3 frames (increase/decrease number as needed).
  for (int i = 0; i < 4; i++) {
    fb = esp_camera_fb_get();
    esp_camera_fb_return(fb);
    fb = NULL;
  }
    
  // Take a new photo
  fb = NULL;  
  fb = esp_camera_fb_get();  
  if(!fb) {
    Serial.println("Camera capture failed");
    delay(1000);
    ESP.restart();
  }  

  // Photo file name
  Serial.printf("Picture file name: %s\n", IMAGE_PATH);
  File file = LittleFS.open(IMAGE_PATH, FILE_WRITE);

  // Insert the data in the photo file
  if (!file) {
    Serial.println("Failed to open file in writing mode");
  }
  else {
    file.write(fb->buf, fb->len); // payload (image), payload length
    Serial.print("The picture has been saved in ");
    Serial.print(IMAGE_PATH);
    Serial.print(" - Size: ");
    Serial.print(fb->len);
    Serial.println(" bytes");
  }
  // Close the file
  file.close();
  esp_camera_fb_return(fb);
}

void setup() {
  mySerial.begin(9600, SERIAL_8N1, 13, 12);
  Serial.begin(115200);
  
  //initalize Little FS to store the image
  initLittleFS();
  
  // Turn-off the 'brownout detector'
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  // Initialize camera
  initCamera();

  //Initialize BLE_Server
  startBLE();

  configuration.api_key = API_KEY;
  authentication.user.email = USER_EMAIL;
  authentication.user.password = USER_PASSWORD;
  configuration.token_status_callback = tokenStatusCallback; 
  
  //used as refernce number for the  photo uploaded in the cloud
  preferences.begin("photo_data", false);

  int lastIndex = preferences.getInt("photo_index", 0);  // Get the last used index or default to 0
  preferences.end();
  delay(100);
}

void loop() {
  static DataCallbacks dataCallbacks(pServer);

  if (!oldDeviceConnected && deviceConnected) {
    Serial.println("Device connected.");
  }

  if (oldDeviceConnected && !deviceConnected) {
    Serial.println("Device disconnected.");
    //mySerial.println("BLE_disconnected");
  }

  oldDeviceConnected = deviceConnected;

  if (captureRequested) {
    captureRequested = false;
    if (CheckWiFiCreds()) {
      // Stop BLE
      stopBLE();
      //esp_coex_preference_set(ESP_COEX_PREFER_WIFI);
      //esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_DEFAULT, ESP_PWR_LVL_N12);
      //delay(100);

      // Start Wi-Fi
      startWiFi();
      WiFi.setSleep(false);
      WiFi.setTxPower(WIFI_POWER_19_5dBm);
      delay(100);

      if (WiFi_Connected){
        Firebase.begin(&configuration, &authentication);
        Firebase.reconnectWiFi(true);
        Serial.println("Firebase begin");

        // Capture and Send Image
        captureSave_photo();
        delay(200);
  
        String cloud_Path = getFileNameWithIndex();

        if (Firebase.ready()){
          Serial.print("Uploading Photo... ");
          if (Firebase.Storage.upload(&fbdo, STORAGE_BUCKET_ID, IMAGE_PATH, mem_storage_type_flash, cloud_Path, "image/jpeg", fcsUploadCallback)){
            Serial.printf("\nDownload URL: %s\n", fbdo.downloadURL().c_str());
          }
          else{
            Serial.println(fbdo.errorReason());
          }
        }
      }
      // Stop Wi-Fi
      stopWiFi();

      // Restart BLE
      //esp_ble_tx_power_set(ESP_BLE_PWR_TYPE_DEFAULT, ESP_PWR_LVL_P7);
      startBLE();
    }
  }

  if (deviceConnected && pinVerified) {
    if (mySerial.available()) {
      String receivedData = mySerial.readStringUntil('\n');
      Serial.print("Received from Serial: ");
      Serial.println(receivedData);

      dataCallbacks.setLastReceivedData(receivedData.c_str());
      dataCallbacks.updateCharacteristic(pDataCharacteristic);
      pDataCharacteristic->notify();
    }
  }
  // Add a delay to reduce CPU usage
  delay(1000);
}

// The Firebase Storage upload callback function
void fcsUploadCallback(FCS_UploadStatusInfo info){
  if (info.status == firebase_fcs_upload_status_init){
    Serial.printf("Uploading file %s (%d) to %s\n", info.localFileName.c_str(), info.fileSize, info.remoteFileName.c_str());
  }
  else if (info.status == firebase_fcs_upload_status_upload){
    Serial.printf("Uploaded %d%s, Elapsed time %d ms\n", (int)info.progress, "%", info.elapsedTime);
  }
  else if (info.status == firebase_fcs_upload_status_complete){
    Serial.println("Upload completed\n");
    FileMetaInfo meta = fbdo.metaData();
    Serial.printf("Name: %s\n", meta.name.c_str());
    Serial.printf("Bucket: %s\n", meta.bucket.c_str());
    Serial.printf("contentType: %s\n", meta.contentType.c_str());
    Serial.printf("Size: %d\n", meta.size);
    Serial.printf("Generation: %lu\n", meta.generation);
    Serial.printf("Metageneration: %lu\n", meta.metageneration);
    Serial.printf("ETag: %s\n", meta.etag.c_str());
    Serial.printf("CRC32: %s\n", meta.crc32.c_str());
    Serial.printf("Tokens: %s\n", meta.downloadTokens.c_str());
    Serial.printf("Download URL: %s\n\n", fbdo.downloadURL().c_str());
  }
  else if (info.status == firebase_fcs_upload_status_error){
    Serial.printf("Upload failed, %s\n", info.errorMsg.c_str());
  }
}
*/