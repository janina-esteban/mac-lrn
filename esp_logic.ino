/*
 * EDGE IMPULSE DATA COLLECTOR (WiFi Multi Version)
 * sensors: MQ-5 (pin 34), MQ-135 (pin 35)
 */

#include <WiFi.h>
#include <WiFiMulti.h>
#include <HTTPClient.h>

// create multiwifi
WiFiMulti wifiMulti;

// this the script link
const char* googleScriptURL = "https://script.google.com/macros/s/AKfycbxrhZdV-0q_8gw9kaSsxiTp0YiyHuCw_1sMxkk4-xWF0SyjI-IX7AyaxEmG3z3kbcbNJQ/exec";

#define MQ5_PIN 34
#define MQ135_PIN 35
#define LED_PIN 2

// categories
enum AirQualityCategory {
  HEALTHY = 0,
  ACCEPTABLE = 1,
  UNHEALTHY = 2,
  ALARMING = 3,
  HAZARDOUS = 4
};

// Timing
unsigned long lastSendTime = 0;
const long sendInterval = 15000; // 15 seconds delay for google sheets

// for averages that are moving
const int NUM_READINGS = 10;
int mq5Readings[NUM_READINGS];
int mq135Readings[NUM_READINGS];
int readIndex = 0;
int mq5Total = 0;
int mq135Total = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  
  // initialize arrays to moving averages
  for (int i = 0; i < NUM_READINGS; i++) {
    mq5Readings[i] = 0;
    mq135Readings[i] = 0;
  }
  
  // --- WIFI CONFIGURATION ---
  // changed wifi to hotspot for now 
  wifiMulti.addAP("janina", "janinaangela");
  
  // this the template for adding wifi
  // wifiMulti.addAP("Home_Wifi_Name", "Home_Password");

  Serial.println("Initializing WiFi...");
  connectToWiFi();
  
  // sensor warm-up
  Serial.println("Warming up sensors (30 seconds)...");
  for(int i = 0; i < 30; i++) {
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    delay(1000);
  }
  digitalWrite(LED_PIN, LOW);
  
  Serial.println("System ready!");
}

void loop() {
  unsigned long currentTime = millis();
  
  int mq5 = analogRead(MQ5_PIN);
  int mq135 = analogRead(MQ135_PIN);
  
  // update the average
  updateMovingAverage(mq5, mq135);
  
  // get the averaged values
  int avgMQ5 = mq5Total / NUM_READINGS;
  int avgMQ135 = mq135Total / NUM_READINGS;
  
  // get average of the sensors
  int sensorAverage = (avgMQ5 + avgMQ135) / 2;
  
  // determine the category
  AirQualityCategory category = getAirQualityCategory(sensorAverage);
  
  // control led based on category
  controlLED(category, currentTime);
  
  // format: "mq5_val, mq135_val, avg_val"
  Serial.print(avgMQ5);
  Serial.print(",");
  Serial.print(avgMQ135);
  Serial.print(",");
  Serial.println(sensorAverage);
  
  // you can uncomment these lines to read them easier
  /*
  Serial.print("MQ5: "); Serial.print(mq5);
  Serial.print(" | MQ135: "); Serial.print(mq135);
  Serial.print(" | Avg: "); Serial.println(sensorAverage);
  */
  
  // send to google sheets every 15 seconds
  if (currentTime - lastSendTime >= sendInterval) {
    sendToGoogleSheets(avgMQ5, avgMQ135, sensorAverage, category);
    lastSendTime = currentTime;
  }
  
  // check wifi connection
  if (wifiMulti.run() != WL_CONNECTED) {
      Serial.println("WiFi signal lost, searching for hotspot...");
      delay(1000);
  }
  
  delay(100); //  10Hz (approx) - for data collection
}

void updateMovingAverage(int mq5, int mq135) {
  mq5Total = mq5Total - mq5Readings[readIndex];
  mq135Total = mq135Total - mq135Readings[readIndex];
  
  mq5Readings[readIndex] = mq5;
  mq135Readings[readIndex] = mq135;
  
  mq5Total = mq5Total + mq5;
  mq135Total = mq135Total + mq135;
  
  readIndex = (readIndex + 1) % NUM_READINGS;
}

AirQualityCategory getAirQualityCategory(int averageValue) {
  if (averageValue <= 500) return HEALTHY;
  else if (averageValue <= 800) return ACCEPTABLE;
  else if (averageValue <= 1000) return UNHEALTHY;
  else if (averageValue <= 1500) return ALARMING;
  else return HAZARDOUS;
}

String getCategoryName(AirQualityCategory category) {
  switch(category) {
    case HEALTHY: return "Healthy";
    case ACCEPTABLE: return "Acceptable";
    case UNHEALTHY: return "Unhealthy";
    case ALARMING: return "Alarming";
    case HAZARDOUS: return "Hazardous";
    default: return "Unknown";
  }
}

void controlLED(AirQualityCategory category, unsigned long currentTime) {
  static unsigned long lastBlinkTime = 0;
  static bool ledState = false;
  
  switch(category) {
    case HEALTHY: digitalWrite(LED_PIN, LOW); break;
    case ACCEPTABLE:
      if (currentTime - lastBlinkTime >= 1000) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
        lastBlinkTime = currentTime;
      }
      break;
    case UNHEALTHY:
      if (currentTime - lastBlinkTime >= 500) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
        lastBlinkTime = currentTime;
      }
      break;
    case ALARMING:
      if (currentTime - lastBlinkTime >= 250) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
        lastBlinkTime = currentTime;
      }
      break;
    case HAZARDOUS: digitalWrite(LED_PIN, HIGH); break;
  }
}

void connectToWiFi() {
  Serial.println("Connecting to WiFi Multi-AP...");
  
  // loop until connected
  // wifiMulti.run() automatically checks the saved list and connects to the best one
  int attempts = 0;
  while (wifiMulti.run() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    digitalWrite(LED_PIN, !digitalRead(LED_PIN)); // Blink while searching
    attempts++;
    if(attempts > 20) {
        Serial.println("\nStill searching... Ensure INTERNET is ON.");
        attempts = 0; // reset counter to keep trying
    }
  }
  
  Serial.println("\nConnected!");
  Serial.print("SSID: ");
  Serial.println(WiFi.SSID());
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  digitalWrite(LED_PIN, LOW);
}

void sendToGoogleSheets(int mq5, int mq135, int average, AirQualityCategory category) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected! Skipping upload.");
    return;
  }
  
  HTTPClient http;
  String url = String(googleScriptURL) + 
               "?mq5=" + String(mq5) + 
               "&mq135=" + String(mq135) +
               "&average=" + String(average) +
               "&category=" + String((int)category) +
               "&device=ESP32_AirMonitor";
  
  http.begin(url);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  
  // this line purely for debugging
  // Serial.println("Sending to Google Sheets..."); 
  
  int httpCode = http.GET();
  
  if (httpCode <= 0) {
    // Serial.println("Error sending data: " + String(httpCode));
  }
  
  http.end();
}
