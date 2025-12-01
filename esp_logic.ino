/*
 * EDGE IMPULSE DATA COLLECTOR
 * sensors: MQ-5 (pin 34), MQ-135 (pin 35)
 */

#include <WiFi.h>
#include <HTTPClient.h>

// WiFi credentials
const char* ssid = "Animo Connect";
const char* password = "";

// Google Apps Script URL
const char* googleScriptURL = "https://script.google.com/macros/s/AKfycbxrhZdV-0q_8gw9kaSsxiTp0YiyHuCw_1sMxkk4-xWF0SyjI-IX7AyaxEmG3z3kbcbNJQ/exec";

// Pins
#define MQ5_PIN 34
#define MQ135_PIN 35
#define LED_PIN 2

// Categories
enum AirQualityCategory {
  HEALTHY = 0,
  ACCEPTABLE = 1,
  UNHEALTHY = 2,
  ALARMING = 3,
  HAZARDOUS = 4
};

// Timing
unsigned long lastSendTime = 0;
const long sendInterval = 30000; // Send every 30 seconds

// For moving average
const int NUM_READINGS = 10;
int mq5Readings[NUM_READINGS];
int mq135Readings[NUM_READINGS];
int readIndex = 0;
int mq5Total = 0;
int mq135Total = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  
  // Initialize arrays for moving average
  for (int i = 0; i < NUM_READINGS; i++) {
    mq5Readings[i] = 0;
    mq135Readings[i] = 0;
  }
  
  // WiFi connection
  connectToWiFi();
  
  // Sensor warm-up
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
  
  // Read sensors
  int mq5 = analogRead(MQ5_PIN);
  int mq135 = analogRead(MQ135_PIN);
  
  // Update moving average
  updateMovingAverage(mq5, mq135);
  
  // Get averaged values
  int avgMQ5 = mq5Total / NUM_READINGS;
  int avgMQ135 = mq135Total / NUM_READINGS;
  
  // Calculate average of both sensors
  int sensorAverage = (avgMQ5 + avgMQ135) / 2;
  
  // Determine air quality category
  AirQualityCategory category = getAirQualityCategory(sensorAverage);
  
  // Control LED based on category
  controlLED(category, currentTime);
  
  // Print to Serial (for Edge Impulse and debugging)
  Serial.print("MQ5: ");
  Serial.print(mq5);
  Serial.print(" | MQ135: ");
  Serial.print(mq135);
  Serial.print(" | Avg: ");
  Serial.print(sensorAverage);
  Serial.print(" | Category: ");
  Serial.println(getCategoryName(category));
  
  // Send to Google Sheets every 30 seconds
  if (currentTime - lastSendTime >= sendInterval) {
    sendToGoogleSheets(avgMQ5, avgMQ135, sensorAverage, category);
    lastSendTime = currentTime;
  }
  
  // Check WiFi every minute
  if (currentTime % 60000 < 100) {
    if (WiFi.status() != WL_CONNECTED) {
      connectToWiFi();
    }
  }
  
  delay(1000); // Read every second
}

void updateMovingAverage(int mq5, int mq135) {
  // Subtract the last reading
  mq5Total = mq5Total - mq5Readings[readIndex];
  mq135Total = mq135Total - mq135Readings[readIndex];
  
  // Add new readings
  mq5Readings[readIndex] = mq5;
  mq135Readings[readIndex] = mq135;
  
  // Add to total
  mq5Total = mq5Total + mq5;
  mq135Total = mq135Total + mq135;
  
  // Advance to next position
  readIndex = (readIndex + 1) % NUM_READINGS;
}

AirQualityCategory getAirQualityCategory(int averageValue) {
  if (averageValue <= 500) {
    return HEALTHY;
  } else if (averageValue <= 800) {
    return ACCEPTABLE;
  } else if (averageValue <= 1000) {
    return UNHEALTHY;
  } else if (averageValue <= 1500) {
    return ALARMING;
  } else {
    return HAZARDOUS;
  }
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
    case HEALTHY:
      digitalWrite(LED_PIN, LOW); // LED off
      break;
      
    case ACCEPTABLE:
      // Slow blink (1 second interval)
      if (currentTime - lastBlinkTime >= 1000) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
        lastBlinkTime = currentTime;
      }
      break;
      
    case UNHEALTHY:
      // Medium blink (500ms interval)
      if (currentTime - lastBlinkTime >= 500) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
        lastBlinkTime = currentTime;
      }
      break;
      
    case ALARMING:
      // Fast blink (250ms interval)
      if (currentTime - lastBlinkTime >= 250) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? HIGH : LOW);
        lastBlinkTime = currentTime;
      }
      break;
      
    case HAZARDOUS:
      // Solid on
      digitalWrite(LED_PIN, HIGH);
      break;
  }
}

void connectToWiFi() {
  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected! IP: " + WiFi.localIP().toString());
    digitalWrite(LED_PIN, HIGH);
    delay(1000);
    digitalWrite(LED_PIN, LOW);
  } else {
    Serial.println("\nFailed to connect!");
    digitalWrite(LED_PIN, LOW);
  }
}

void sendToGoogleSheets(int mq5, int mq135, int average, AirQualityCategory category) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected!");
    return;
  }
  
  HTTPClient http;
  
  // Create URL with parameters
  String url = String(googleScriptURL) + 
               "?mq5=" + String(mq5) + 
               "&mq135=" + String(mq135) +
               "&average=" + String(average) +
               "&category=" + String((int)category) +
               "&device=ESP32_AirMonitor";
  
  http.begin(url);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  
  Serial.println("Sending to Google Sheets...");
  digitalWrite(LED_PIN, HIGH);
  
  int httpCode = http.GET();
  
  if (httpCode > 0) {
    String response = http.getString();
    Serial.println("Response: " + response);
  } else {
    Serial.println("Error sending data: " + String(httpCode));
  }
  
  http.end();
  digitalWrite(LED_PIN, LOW);
}
