//WiFiUtils.cpp

#include "WiFiUtils.h"

bool CheckWiFiCreds() {                                             // this function checks if the SSID and password is present in the flash memory
  preferences.begin("Credentials", true);                           // Open the preferences in read-only mode
  String ssid = preferences.getString("ssid", "");                  // Retrieve SSID, default is empty string if not found
  String password = preferences.getString("password", "");          // Retrieve Password, default is empty string if not found
  preferences.end();                                                // Close the preferences
  if (ssid.length() > 0 && password.length() > 0) {
    //Serial.println("Stored SSID and Password found, disconnecting BLE");
    return true;
  } else {
    Serial.println("No stored SSID or Password found in flash memory.");
    return false;
  }
  ssid.clear();
  ssid = "";
  password.clear();
  password = "";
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
    //Serial.print("SSID: ");
    //Serial.println(ssid);                                  
    //Serial.print("Password: ");
    //Serial.println(password);                              
    WiFi.begin(ssid, password);                           
    delay(50);
    unsigned long disconnect_interval = millis();
    while (WiFi.status() != WL_CONNECTED) {
      delay(10);
      //Serial.println("Connecting to WiFi...");
      if (millis() - disconnect_interval >= 10000) {  //try to connect to wifi within 10 sec
        break;
      }
    }
    if(WiFi.status() == WL_CONNECTED){
    Serial.println("Connected to WiFi!");
    WiFi_Connected = true;
    }else
      Serial.println("Network connection Failed");
  }else {
    //Serial.println("No stored SSID or Password found in flash memory.");
    //Enter the new ssid and password from the flash
  }
  delay(50);
  ssid.clear();
  password.clear();
  ssid = "";
  password = "";
}

void stopWiFi() {//This function stops the Wifi after the image is successfully transferred to the cloud server
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  //Serial.println("WiFi Stopped");
  WiFi_Connected = false; 
}