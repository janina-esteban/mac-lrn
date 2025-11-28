/*
 * EDGE IMPULSE DATA COLLECTOR
 * sensors: MQ-5 (pin 34), MQ-135 (pin 35)
 */

#define PIN_MQ5 34    
#define PIN_MQ135 35 
#define INTERNAL_LED 2 

// this for timer
unsigned long previousMillis = 0;
int ledState = LOW;

void setup() {
  Serial.begin(115200);
  pinMode(INTERNAL_LED, OUTPUT);
  
  // just to check if program loaded
  digitalWrite(INTERNAL_LED, HIGH); delay(200);
  digitalWrite(INTERNAL_LED, LOW); delay(200);
}

void loop() {
  unsigned long currentMillis = millis();

  // get the raw values
  int mq5 = analogRead(PIN_MQ5);
  int mq135 = analogRead(PIN_MQ135);

  // find the worst case
  int maxReading = max(mq5, mq135);

  // case 1 means it's clean air
  if (maxReading < 200) {
    digitalWrite(INTERNAL_LED, LOW); // always off
  }
  
  // case 2 means it's dangerous
  else if (maxReading > 2500) {
    digitalWrite(INTERNAL_LED, HIGH); // always on
  }
  
  // this one blinks, the faster = the more dangerous
  else { 
    // for sorta dangerous it's about 500 then if approaching dangerous, it's 100
    long interval = (maxReading < 1000) ? 500 : 100;

    // timer for blink
    if (currentMillis - previousMillis >= interval) {
      previousMillis = currentMillis; // reset timer

      // toggle led state
      if (ledState == LOW) {
        ledState = HIGH;
      } else {
        ledState = LOW;
      }
      digitalWrite(INTERNAL_LED, ledState);
    }
  }

  // prints the data into this format [mq5,mq135]
  Serial.print(mq5);
  Serial.print(",");
  Serial.println(mq135);

  delay(50); // keep sampling at about ~20hz
}
