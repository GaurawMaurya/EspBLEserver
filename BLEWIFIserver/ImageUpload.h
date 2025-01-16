// ImageUpload.h
#ifndef IMAGEUPLOAD_H
#define IMAGEUPLOAD_H

#include <HTTPClient.h>
#include <base64.h> 
#include "ConfigFile.h"
#include "CameraConfig.h"

// API details

// Enter Authorized Email and Password
#define USER_EMAIL "zenyor"
//#define USER_PASSWORD ""

#define SERVER_URL "https://zenyor-api.dealopia.com/api/upload-photo"
//#define JWT_TOKEN "your-JWT-token"  // JWT token for authentication

void sendImageToServer();

#endif