 //
 // WebServer.cpp
 // Implementation of the web server for temperature control
 //

 #include "WebServer.h"

 #include <ArduinoJson.h>
 #include <WiFi.h>
 #include <atomic>

 static std::atomic<uint32_t> disconnectCount{0};
 static std::atomic<uint8_t> lastDisconnectReason{0};

 // Static instance pointer for callback functions
 static WebServerManager* g_webServer = nullptr;

 WebServerManager::WebServerManager(TemperatureController& tempController)
     : tempController(tempController), server(80)
 {
     g_webServer = this;
 }

 void WebServerManager::begin() {
     WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
         lastDisconnectReason = info.wifi_sta_disconnected.reason;
         ++disconnectCount;
     }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

     server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
         extern const uint8_t pageStart[] asm("_binary_data_index_html_start");
         extern const uint8_t pageEnd[] asm("_binary_data_index_html_end");
         request->send(200, "text/html", pageStart, pageEnd - pageStart);
     });

     // Set temperature endpoint
     server.on("/set_temp", HTTP_POST, [](AsyncWebServerRequest* request) {
         g_webServer->handleSetTemperature(request);
     });

     // Status API (JSON)
     server.on("/status", HTTP_GET, [](AsyncWebServerRequest* request) {
         g_webServer->handleStatus(request);
     });

     // Temperature history API (JSON)
     server.on("/history", HTTP_GET, [](AsyncWebServerRequest* request) {
         g_webServer->handleHistory(request);
     });

     // Handle not found
     server.onNotFound([](AsyncWebServerRequest* request) {
         g_webServer->handleNotFound(request);
     });

     server.begin();
     Serial.println("Web server started");
 }

 void WebServerManager::handleClients() {
     // ESPAsyncWebServer v3.x handles clients internally
 }

 void WebServerManager::handleSetTemperature(AsyncWebServerRequest* request) {
     if (!request->hasArg("temp")) {
         request->send(400, "text/plain", "Missing temperature parameter");
         return;
     }

     float temp = request->arg("temp").toFloat();

     // Validate range
     if (temp < MIN_TARGET_TEMP || temp > MAX_TARGET_TEMP) {
         request->send(400, "text/plain",
             String("Temperature must be between ") + MIN_TARGET_TEMP + " and " + MAX_TARGET_TEMP + "°C");
         return;
     }

     tempController.setTargetTemperature(temp);
     tempController.saveTargetTemperature();

     request->send(200, "text/plain", "Temperature set to " + String(temp, 1) + "°C");
 }

 void WebServerManager::handleStatus(AsyncWebServerRequest* request) {
     JsonDocument doc;
     doc["current_temp"] = tempController.readTemperature(false);
     doc["target_temp"] = tempController.getTargetTemperature();
     doc["cooling_active"] = tempController.isCooling();
     doc["heating_active"] = tempController.isHeating();
     doc["wifi_connected"] = WiFi.isConnected();
     doc["wifi_rssi_dbm"] = WiFi.RSSI();
     doc["wifi_disconnects"] = disconnectCount.load();
     doc["last_disconnect_reason"] = lastDisconnectReason.load();
     doc["uptime_s"] = millis() / 1000;
     doc["free_heap"] = ESP.getFreeHeap();
     doc["min_free_heap"] = ESP.getMinFreeHeap();
     doc["largest_free_block"] = ESP.getMaxAllocHeap();
     doc["firmware_md5"] = ESP.getSketchMD5();

     String json;
     serializeJson(doc, json);

     request->send(200, "application/json", json);
 }

 void WebServerManager::handleNotFound(AsyncWebServerRequest* request) {
     request->send(404, "text/plain", "Not Found");
 }

void WebServerManager::handleHistory(AsyncWebServerRequest* request) {
    int hours = 1;
    if (request->hasArg("hours")) {
        hours = constrain(request->arg("hours").toInt(), 1, 24);
    }

    // Statiskt = inte på async_tcp-stacken (handlers körs sekventiellt i samma task)
    static float temps[HISTORY_COUNT];
    static uint32_t timestamps[HISTORY_COUNT];
    static uint8_t states[HISTORY_COUNT];
    int total = tempController.getHistory(temps, timestamps, states, HISTORY_COUNT);

    const int MAX_POINTS = 240;
    int window = min(hours * 60, total);   // senaste 'window' punkterna
    int start  = total - window;
    int out    = min(window, MAX_POINTS);

    JsonDocument doc;
    JsonArray arr = doc["data"].to<JsonArray>();

    for (int i = 0; i < out; i++) {
        // Jämnt fördelat över fönstret, inkluderar både första och sista punkten
        int src = (out == 1) ? start + window - 1
                             : start + (long)i * (window - 1) / (out - 1);
        float t = temps[src];
        JsonObject p = arr.add<JsonObject>();
        p["t"] = timestamps[src];
        p["temp"] = isnan(t) ? -127.0f : t;   // frontend filtrerar < -50
        p["s"] = states[src];
    }

    String json;
    serializeJson(doc, json);
    request->send(200, "application/json", json);
}
