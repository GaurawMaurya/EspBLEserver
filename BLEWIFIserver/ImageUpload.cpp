// ImageUpload.cpp
#include "ImageUpload.h"

void sendImageToServer() {
  // Open the image file from LittleFS
  File file = LittleFS.open(IMAGE_PATH, "r");
  if (!file) {
    Serial.println("Failed to open file for reading");
    return;
  }

  size_t fileSize = file.size();
  if (fileSize == 0) {
    Serial.println("File is empty");
    file.close();
    return;
  }

  Serial.printf("File size: %d bytes\n", fileSize);

  // Allocate buffer to read the file
  uint8_t* buffer = (uint8_t*)malloc(fileSize);
  if (!buffer) {
    Serial.println("Failed to allocate memory for image buffer");
    file.close();
    return;
  }

  file.read(buffer, fileSize);
  file.close();

  // Encode image in Base64
  String base64Image = base64::encode(buffer, fileSize);
  free(buffer); // Free the image buffer immediately

  //Serial.println("Image encoded in Base64");

  // Prepare the JSON payload
  String payload = "{\"user_id\":\"zenyor\", \"photo\":\"data:image/jpeg;base64," + base64Image + "\"}";
  base64Image = ""; // Clear Base64 string to free memory

  // Optional: Add basic authentication
  // String Auth = base64::encode(String(USER_EMAIL) + ":" + String(USER_PASSWORD));

  // Send the HTTP POST request
  HTTPClient http;
  http.begin(SERVER_URL);
  http.addHeader("Content-Type", "application/json");
  // http.addHeader("Authorization", "Basic " + Auth);

  int httpResponseCode = http.POST(payload);
  payload = ""; // Clear payload to free memory

  // Handle the response
  if (httpResponseCode > 0) {
    String response = http.getString();
    Serial.printf("HTTP Response Code: %d\n", httpResponseCode);
    Serial.println("Response: " + response);

    if (httpResponseCode == 200 || httpResponseCode == 201) {
      Serial.println("Image sent successfully! Deleting local file...");
      LittleFS.remove(IMAGE_PATH);
    } else {
      Serial.printf("Server error: %d\n", httpResponseCode);
    }
  } else {
    Serial.printf("HTTP request failed: %s\n", http.errorToString(httpResponseCode).c_str());
  }
  httpResponseCode = NULL;
  http.end(); // Close the HTTP connection
  base64Image.clear();
  payload.clear();
  Serial.println("Free Heap after sending data: " + String(ESP.getFreeHeap()));
  // Optional: Print detailed heap information
  //heap_caps_print_heap_info(MALLOC_CAP_8BIT);
}
