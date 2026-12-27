//
// WebServer.h
// ESP32 Web Server for configuring target temperature
//

#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include "TemperatureController.h"

class WebServerManager {
public:
    WebServerManager(TemperatureController& tempController);
    
    void begin();
    void handleClients();
    
private:
    TemperatureController& tempController;
    AsyncWebServer server{80};
    
    // History request parameters
    int historyStart;  // Start index for pagination
    int historyCount;  // Number of points to return
    
    // Route handlers
    void handleNotFound(AsyncWebServerRequest* request);
    void handleSetTemperature(AsyncWebServerRequest* request);
    void handleStatus(AsyncWebServerRequest* request);
    void handleHistory(AsyncWebServerRequest* request);
};
