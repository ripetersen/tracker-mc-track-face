#include "BotleticsSIM7000.h"
#include <SoftwareSerial.h>

#define PWRKEY  6
#define RST     7
#define TX      10
#define RX      11

SoftwareSerial modemSS = SoftwareSerial(TX, RX);
Botletics_modem_LTE modem = Botletics_modem_LTE();

void setup() {
  Serial.begin(9600);
  Serial.println(F("SIM7000 GPS Test - Starting..."));

  pinMode(RST, OUTPUT);
  digitalWrite(RST, HIGH);

  modem.powerOn(PWRKEY);

  modemSS.begin(9600);

  if (!modem.begin(modemSS)) {
    Serial.println(F("Couldn't find SIM7000! Press reset after green PWR LED lights up."));
    while (1);
  }
  Serial.println(F("SIM7000 Found!"));

  // Turn GPS on
  modem.enableGPS(false);
  delay(500);
  if (modem.enableGPS(true)) {
    Serial.println(F("GPS on. Waiting for fix..."));
  } else {
    Serial.println(F("WARNING: Failed to turn on GPS."));
  }
}

void loop() {
  float lat, lon, speed, heading, altitude;

  if (modem.getGPS(&lat, &lon, &speed, &heading, &altitude)) {
    Serial.println(F("---------------------------"));
    Serial.print(F("Latitude:  ")); Serial.println(lat, 6);
    Serial.print(F("Longitude: ")); Serial.println(lon, 6);
    Serial.print(F("Map: https://www.google.com/maps?q="));
    Serial.print(lat, 6); Serial.print(","); Serial.println(lon, 6);
  } else {
    Serial.println(F("Waiting for GPS fix..."));
  }

  delay(5000);
}
