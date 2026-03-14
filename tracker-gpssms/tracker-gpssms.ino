#include "BotleticsSIM7000.h"
#include <SoftwareSerial.h>

#define PWRKEY     6
#define RST        7
#define TX         10
#define RX         11
#define BUTTON_PIN 2

#define SMS_NUMBER "+16198662782"  // Replace with destination number

SoftwareSerial modemSS = SoftwareSerial(TX, RX);
Botletics_modem_LTE modem = Botletics_modem_LTE();

bool gpsFix = false;
float lastLat = 0, lastLon = 0;

volatile bool buttonPressed = false;

void buttonISR() {
  buttonPressed = true;
}

void flushModem() {
  delay(100);
  while (modemSS.available()) modemSS.read();
}

void restartGPS() {
  modem.enableGPS(false);
  delay(500);
  modem.enableGPS(true);
}

void sendLocationSMS() {
  if (!gpsFix) {
    Serial.println(F("No GPS fix yet, can't send SMS."));
    return;
  }

  uint8_t net = modem.getNetworkStatus();
  Serial.print(F("Network: ")); Serial.println(net);
  if (net != 1 && net != 5) {
    Serial.println(F("Not registered, skipping SMS."));
    return;
  }

  char latStr[12], lonStr[12];
  dtostrf(lastLat, 9, 6, latStr);
  dtostrf(lastLon, 10, 6, lonStr);

  char body[100];
  snprintf(body, sizeof(body), "GPS: %s,%s https://maps.google.com/maps?q=%s,%s",
           latStr, lonStr, latStr, lonStr);

  Serial.println(F("Sending SMS..."));
  if (modem.sendSMS(SMS_NUMBER, body)) {
    Serial.println(F("SMS sent!"));
  } else {
    Serial.println(F("SMS failed."));
  }

  // SMS disrupts GPS — flush serial and cycle GPS to restore
  flushModem();
  restartGPS();
  Serial.println(F("GPS restarted after SMS."));
}

void setup() {
  Serial.begin(9600);
  Serial.println(F("GPS+SMS Tracker starting..."));

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), buttonISR, FALLING);
  pinMode(RST, OUTPUT);
  digitalWrite(RST, HIGH);

  modem.powerOn(PWRKEY);
  modemSS.begin(9600);

  if (!modem.begin(modemSS)) {
    Serial.println(F("Couldn't find SIM7000! Press reset after green PWR LED lights."));
    while (1);
  }
  Serial.println(F("SIM7000 found."));

  flushModem();

  restartGPS();
  Serial.println(F("GPS on. Waiting for fix..."));
}

void loop() {
  // Diagnostic: raw pin state every loop
  Serial.print(F("PIN2=")); Serial.print(digitalRead(BUTTON_PIN));
  Serial.print(F(" ISR_flag=")); Serial.println(buttonPressed);

  // Button check — ISR flag OR direct pin read as fallback
  if (buttonPressed || digitalRead(BUTTON_PIN) == LOW) {
    Serial.println(F(">>> Button event detected"));
    buttonPressed = false;
    delay(50);  // debounce
    int pinState = digitalRead(BUTTON_PIN);
    Serial.print(F(">>> Pin after debounce: ")); Serial.println(pinState);
    if (pinState == LOW) {
      sendLocationSMS();
      while (digitalRead(BUTTON_PIN) == LOW);  // wait for release
      Serial.println(F(">>> Button released"));
    } else {
      Serial.println(F(">>> Debounce rejected (noise/bounce)"));
    }
  }

  float lat, lon, speed, heading, altitude;
  if (modem.getGPS(&lat, &lon, &speed, &heading, &altitude)) {
    gpsFix = true;
    lastLat = lat;
    lastLon = lon;
    Serial.println(F("---------------------------"));
    Serial.print(F("Lat: ")); Serial.println(lat, 6);
    Serial.print(F("Lon: ")); Serial.println(lon, 6);
    Serial.print(F("Map: https://maps.google.com/maps?q="));
    Serial.print(lat, 6); Serial.print(F(",")); Serial.println(lon, 6);
  } else {
    Serial.println(F("Waiting for GPS fix..."));
  }

  delay(5000);
}
