#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <U8g2lib.h>

// ---------- WiFi ----------
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// ---------- OLED ----------
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0);

// ---------- API ----------
String apiUrl = "https://marine-api.open-meteo.com/v1/marine?latitude=9.9399&longitude=76.2602&hourly=sea_level_height_msl&current=sea_level_height_msl";

// Store data
#define MAX_POINTS 200
float seaLevel[MAX_POINTS];
String timeStamp[MAX_POINTS];
int dataCount = 0;

void setup() {
  Serial.begin(115200);
  u8g2.begin();

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  
  fetchTideData();
  displayTide();
}

void loop() {
  // refresh every hour
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate > 3600000) {
    fetchTideData();
    displayTide();
    lastUpdate = millis();
  }
}

void fetchTideData() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(apiUrl);
    int httpCode = http.GET();

    if (httpCode == 200) {
      String payload = http.getString();
      Serial.println("API Data received!");

      // Parse JSON
      DynamicJsonDocument doc(8000);
      DeserializationError err = deserializeJson(doc, payload);
      if (err) {
        Serial.println("JSON parse error");
        return;
      }

      JsonArray values = doc["hourly"]["sea_level_height_msl"];
      JsonArray times = doc["hourly"]["time"];

      dataCount = min((int)values.size(), MAX_POINTS);
      for (int i = 0; i < dataCount; i++) {
        seaLevel[i] = values[i];
        timeStamp[i] = (const char*)times[i];
      }
    } else {
      Serial.println("API fetch failed!");
    }
    http.end();
  }
}

void displayTide() {
  if (dataCount < 3) return; // need at least 3 points to detect peaks

  int currentIndex = 0; // index 0 = current hour
  float currentSea = seaLevel[currentIndex];

  // Detect if current tide is high or low
  String tideStatus = "Rising";
  if (seaLevel[currentIndex] > seaLevel[currentIndex-1] && seaLevel[currentIndex] > seaLevel[currentIndex+1]) {
    tideStatus = "High Tide";
  } else if (seaLevel[currentIndex] < seaLevel[currentIndex-1] && seaLevel[currentIndex] < seaLevel[currentIndex+1]) {
    tideStatus = "Low Tide";
  } else if (seaLevel[currentIndex] < seaLevel[currentIndex+1]) {
    tideStatus = "Rising";
  } else {
    tideStatus = "Falling";
  }

  // Find next high tide & low tide
  String nextHigh = "N/A";
  String nextLow = "N/A";

  for (int i = currentIndex+1; i < dataCount-1; i++) {
    if (seaLevel[i] > seaLevel[i-1] && seaLevel[i] > seaLevel[i+1]) {
      nextHigh = timeStamp[i];
      break;
    }
  }
  for (int i = currentIndex+1; i < dataCount-1; i++) {
    if (seaLevel[i] < seaLevel[i-1] && seaLevel[i] < seaLevel[i+1]) {
      nextLow = timeStamp[i];
      break;
    }
  }

  // --- Display on OLED ---
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_ncenB08_tr);

  u8g2.setCursor(0, 12);
  u8g2.print("Tide Status: ");
  u8g2.print(tideStatus);

  u8g2.setCursor(0, 28);
  u8g2.print("Sea Level: ");
  u8g2.print(currentSea, 2);
  u8g2.print(" m");

  u8g2.setCursor(0, 44);
  u8g2.print("Next High: ");
  u8g2.print(nextHigh);

  u8g2.setCursor(0, 60);
  u8g2.print("Next Low: ");
  u8g2.print(nextLow);

  u8g2.sendBuffer();
}
