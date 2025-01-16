//CameraConfig.cpp

#include "CameraConfig.h"

void initLittleFS(){
  if (!LittleFS.begin(true)) {
    //Serial.println("An Error has occurred while mounting LittleFS");
    LittleFS.format();
    if (!LittleFS.begin(true)) {
      //Serial.println("Failed to initialize LittleFS after formatting");
      ESP.restart();
    }
  }
  else {
    delay(100);
    //Serial.println("LittleFS mounted successfully");
  }
}

/*String getFileNameWithIndex(){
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
}*/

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
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 12;
    config.fb_count = 2;
  } else {
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 18;
    config.fb_count = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    //Serial.printf("Camera init failed with error 0x%x", err);
    ESP.restart();
  } 
}

// Capture Photo and Save it to File system
void captureSave_photo( void ) {
  //Serial.println("Free Heap before capturing image: " + String(ESP.getFreeHeap()));
  //ESP.getFreeHeap();
  const char* filePath = IMAGE_PATH;

  // Check if the file already exists and delete it if necessary
  if (LittleFS.exists(filePath)) {
    //Serial.println("Previous image found. Deleting...");
    LittleFS.remove(filePath);  // Delete the previous image
  }
  
  digitalWrite(ONBOADLED, HIGH); //onboard led for flash

  camera_fb_t* fb = NULL;
  // Skip first 3 frames (increase/decrease number as needed).
  for (uint8_t i = 0; i < 4; i++) {
    fb = esp_camera_fb_get();
    esp_camera_fb_return(fb);
    fb = NULL;
    delay(100);
  }
    
  // Take a new photo
  fb = NULL;  
  fb = esp_camera_fb_get();  
  if(!fb) {
    //Serial.println("Camera capture failed");
    delay(1000);
    ESP.restart();
  }  
  
  digitalWrite(ONBOADLED, LOW);
  delay(100);
  // Photo file name
  //Serial.printf("Picture file name: %s\n", IMAGE_PATH);
  File file = LittleFS.open(IMAGE_PATH, FILE_WRITE);

  // Insert the data in the photo file
  if (!file) {
    //Serial.println("Failed to open file in writing mode");
  }
  else {
    file.write(fb->buf, fb->len); // payload (image), payload length
    //Serial.print("The picture has been saved in ");
    //Serial.print(IMAGE_PATH);
    //Serial.print(" - Size: ");
    //Serial.print(fb->len);
    //Serial.println(" bytes");
  }
  // Close the file
  file.close();
  esp_camera_fb_return(fb);
  //Serial.println("Free Heap after image Capturing: " + String(ESP.getFreeHeap()));
  //ESP.getFreeHeap();
  delay(100);
}