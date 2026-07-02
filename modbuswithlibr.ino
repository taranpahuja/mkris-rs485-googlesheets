// #include <WiFi.h>
// #include <WebServer.h>
// #include <HTTPClient.h>
// #include <ArduinoJson.h>
#include "ModbusReceiver.hpp"

// ================= PINS =================
#define MODBUS_RX_PIN 17
#define MODBUS_TX_PIN 16
#define SLAVE_ID 1

// ================= WIFI =================
// const char* ssid     = "Airtel_dine_2.4g";
// const char* password = "A9nkitk8895!@#2";

// ================= GOOGLE SCRIPT =================
// String serverName = "https://script.google.com/macros/s/AKfycbxBCilY12cjJd9cjtW3-uy0FmNz0321Gy3h7eTN8v8Wirkm7H7T1rRzlbh2dzmUVshr/exec";

// ================= WEB SERVER =================
// WebServer server(80);

// ================= TELEMETRY VALUES =================
float voltage   = 220.0;
float current   = 10.0;
float pf        = 0.96;
float frequency = 50.0;

String mode  = "AUTO";
String relay = "OFF";

unsigned long previousMillis = 0;

// ================= MODBUS =================
ModbusReceiver modbus;

// ================= HELPER FUNCTIONS =================
float pollMeterFloat(uint16_t address) {
    modbus.requestHoldingRegisters(SLAVE_ID, address, 2);

    unsigned long startTime = millis();
    bool responseReceived = false;

    while (millis() - startTime < 1500) {
        modbus.handleData();
        if (modbus.dataReady) {
            responseReceived = true;
            break;
        }
        delay(10);
    }

    if (responseReceived) {
        uint8_t buffer[256];
        int len = modbus.readData(buffer);

        if (len >= 9 && buffer[1] == 0x03 && buffer[2] == 0x04) {
            uint8_t A = buffer[3];
            uint8_t B = buffer[4];
            uint8_t C = buffer[5];
            uint8_t D = buffer[6];

            uint32_t combined =
                ((uint32_t)A << 24) |
                ((uint32_t)B << 16) |
                ((uint32_t)C << 8)  |
                D;

            float value;
            memcpy(&value, &combined, sizeof(float));
            return value;
        } else {
            Serial.println("[!] Invalid Modbus response length or format.");
        }
    } else {
        Serial.println("[!] Modbus request timed out.");
    }

    return NAN;
}

/*
void reconnectWiFi() {
    if (WiFi.status() == WL_CONNECTED) return;
    Serial.println("\nWiFi connection lost. Reconnecting...");
    WiFi.disconnect();
    WiFi.begin(ssid, password);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
        delay(500);
        Serial.print(".");
    }
    if (WiFi.status() == WL_CONNECTED) Serial.println("\nReconnected to WiFi!");
}
*/

/*
void fetchSheetData() {
    if (WiFi.status() != WL_CONNECTED) return;
    HTTPClient http;
    String url = serverName + "?action=read";
    http.begin(url);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(5000);

    if (http.GET() == 200) {
        String payload = http.getString();
        JsonDocument doc;
        if (!deserializeJson(doc, payload))
            relay = doc["relay"].as<String>();
    }

    http.end();
}
*/

/*
void sendToGoogleSheets() {
    if (WiFi.status() != WL_CONNECTED) return;

    HTTPClient http;

    String url = serverName
               + "?action=write"
               + "&voltage="   + String(voltage, 2)
               + "&current="   + String(current, 2)
               + "&pf="        + String(pf, 2)
               + "&frequency=" + String(frequency, 1);

    http.begin(url);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(5000);
    http.GET();
    http.end();
}
*/

/*
================= WEB PAGE =================

String webpage = R"rawliteral(
<!DOCTYPE html>
<html>
...
</html>
)rawliteral";

================= SERVER HANDLERS =================

void handleRoot() {
    server.send(200, "text/html", webpage);
}

void handleData() {
    String json = "{";
    json += "\"voltage\":"    + String(voltage, 2);
    json += ",\"current\":"   + String(current, 2);
    json += ",\"pf\":"        + String(pf, 2);
    json += ",\"frequency\":" + String(frequency, 2);
    json += ",\"mode\":\""    + mode  + "\"";
    json += ",\"relay\":\""   + relay + "\"";
    json += "}";
    server.send(200, "application/json", json);
}
*/

// ================= SETUP =================
void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("\n--- ESP32 Booting ---");

    modbus.begin(MODBUS_RX_PIN, MODBUS_TX_PIN);

    /*
    Serial.println("Connecting to WiFi...");
    WiFi.begin(ssid, password);

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }

    Serial.println("\nWiFi Connected! IP: " + WiFi.localIP().toString());

    server.on("/", handleRoot);
    server.on("/data", handleData);
    server.begin();
    */

    Serial.println("Setup Complete.");
}

// ================= LOOP =================
void loop() {

    // server.handleClient();
    // reconnectWiFi();

    unsigned long currentMillis = millis();

    if (currentMillis - previousMillis >= 5000) {
        previousMillis = currentMillis;

        // fetchSheetData();

        Serial.println("Requesting Voltage...");

        for (int attempt = 0; attempt < 3; attempt++) {
            float v = pollMeterFloat(1);

            if (!isnan(v)) {
                voltage = v;
                Serial.print("SUCCESS - Voltage: ");
                Serial.println(voltage);
                break;
            }

            Serial.println("Retrying voltage read...");
            delay(500);
        }

        delay(1000);

        Serial.println("Requesting Current...");

        for (int attempt = 0; attempt < 3; attempt++) {
            float c = pollMeterFloat(12);

            if (!isnan(c)) {
                current = c;
                Serial.print("SUCCESS - Current: ");
                Serial.println(current);
                break;
            }

            Serial.println("Retrying current read...");
            delay(500);
        }

        pf = 0.96;

        // sendToGoogleSheets();

        Serial.println("\n===== METER DATA =====");
        Serial.print("Voltage: ");
        Serial.println(voltage);

        Serial.print("Current: ");
        Serial.println(current);

        Serial.print("PF: ");
        Serial.println(pf);

        Serial.print("Frequency: ");
        Serial.println(frequency);
    }
}