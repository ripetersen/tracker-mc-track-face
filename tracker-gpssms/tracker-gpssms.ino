#include "BotleticsSIM7000.h"

#define PWRKEY     6
#define RST        7
#define BUTTON_PIN 2
#define GPS_LED    4

#define SMS_NUMBER "+16198662782"
#define DEFAULT_LAT 32.773831
#define DEFAULT_LON 117.069481

// Hardware Serial1: TX1=pin18, RX1=pin19
// Pins 10 and 11 (shield default SoftwareSerial) are set INPUT (hi-Z) in
// setup so they don't fight the jumper wires to Serial1.
Botletics_modem_LTE modem = Botletics_modem_LTE();

bool gpsFix = false;
float lastLat = 0, lastLon = 0;

void flushModem() {
  delay(20);
  while (Serial1.available()) Serial1.read();
}

// Wait ms while draining modem and polling button. Returns true if button pressed.
bool waitAndDrain(unsigned long ms) {
  unsigned long until = millis() + ms;
  while (millis() < until) {
    while (Serial1.available()) Serial1.read();
    if (digitalRead(BUTTON_PIN) == LOW) {
      delay(50);
      if (digitalRead(BUTTON_PIN) == LOW) return true;
    }
    delay(10);
  }
  return false;
}

void initModem() {
  flushModem();
  modem.sendCheckReply(F("AT+CREG=0"),  F("OK"));
  modem.sendCheckReply(F("AT+CGREG=0"), F("OK"));
  modem.sendCheckReply(F("AT+CEREG=0"), F("OK"));
  flushModem();
  modem.enableGPS(false);
  waitAndDrain(100);
  modem.enableGPS(true);
  waitAndDrain(500);
  modem.sendCheckReply(F("AT+CGNSURC=0"), F("OK"));
  flushModem();
  Serial.println(F("GPS on. Waiting for fix..."));
}

void sendLocationSMS() {
  float sendLat = gpsFix ? lastLat : DEFAULT_LAT;
  float sendLon = gpsFix ? lastLon : DEFAULT_LON;
  if (!gpsFix) Serial.println(F("No GPS fix — using default location."));

  uint8_t net = modem.getNetworkStatus();
  Serial.print(F("Network: ")); Serial.println(net);
  if (net != 1 && net != 5) {
    Serial.println(F("Not registered — attempting SMS anyway"));
  }

  char latStr[12], lonStr[12];
  dtostrf(sendLat, 9, 6, latStr);
  dtostrf(sendLon, 10, 6, lonStr);
  char body[100];
  snprintf(body, sizeof(body), "Ruby needs help at https://maps.google.com/maps?q=%s,%s",
           latStr, lonStr);

  Serial.println(F("Sending SMS..."));
  if (modem.sendSMS(SMS_NUMBER, body)) {
    Serial.println(F("SMS sent!"));
  } else {
    Serial.println(F("SMS failed."));
  }

  flushModem();
}

void setup() {
  Serial.begin(9600);
  Serial.println(F("GPS+SMS Tracker starting..."));

  // Tri-state the shield's default SoftwareSerial pins so they don't
  // interfere with the jumper wires running to Serial1 (pins 18/19).
  pinMode(10, INPUT);
  pinMode(11, INPUT);

  pinMode(GPS_LED, OUTPUT);
  digitalWrite(GPS_LED, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(RST, OUTPUT);
  digitalWrite(RST, HIGH);

  modem.powerOn(PWRKEY);

  // SIM7000 factory default baud is 115200 — try that first.
  // If the modem was previously saved at 9600, try that as fallback.
  Serial1.begin(115200);
  if (!modem.begin(Serial1)) {
    Serial.println(F("Not found at 115200, trying 9600..."));
    Serial1.end();
    Serial1.begin(9600);
    if (!modem.begin(Serial1)) {
      Serial.println(F("Couldn't find SIM7000! Press reset after green PWR LED lights."));
      while (1);
    }
    // Save 115200 into modem NVM for next boot
    modem.setBaudrate(115200);
    Serial1.end();
    Serial1.begin(115200);
    modem.begin(Serial1);
  }
  Serial.println(F("SIM7000 found."));
  initModem();
}

void loop() {
  static uint8_t commsFailCount = 0;

  flushModem();
  int8_t gpsStatus = modem.GPSstatus();
  Serial.print(F("GPS status: ")); Serial.println(gpsStatus);

  digitalWrite(GPS_LED, gpsStatus >= 2 ? HIGH : LOW);

  if (gpsStatus < 0) {
    commsFailCount++;
    Serial.print(F("No modem response (fail #")); Serial.print(commsFailCount); Serial.println(F(")"));
    if (commsFailCount >= 3) {
      Serial.println(F("Modem unresponsive — re-initialising"));
      commsFailCount = 0;
      if (!modem.begin(Serial1)) {
        Serial.println(F("Modem lost — halting"));
        while (1);
      }
      Serial.println(F("Modem re-initialised"));
      initModem();
    }
  } else if (gpsStatus == 0) {
    commsFailCount = 0;
    Serial.println(F("GPS engine off — re-enabling"));
    modem.enableGPS(true);
    delay(500);  // plain delay — button handled by waitAndDrain(5000) below
    modem.sendCheckReply(F("AT+CGNSURC=0"), F("OK"));
  } else if (gpsStatus == 1) {
    commsFailCount = 0;
    Serial.println(F("Waiting for GPS fix..."));
  } else {
    commsFailCount = 0;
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
    }
  }

  if (waitAndDrain(5000)) {
    while (digitalRead(BUTTON_PIN) == LOW);
    sendLocationSMS();
  }
}
