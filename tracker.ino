#include "BotleticsSIM7000.h"

#define SIMCOM_7000

#define PWRKEY     6
#define RST        7
#define BUTTON_PIN 2

// Hardware Serial1 on Mega: pin 18 (TX1) and pin 19 (RX1)
// Wire shield TX  -> Mega pin 19 (RX1)
// Wire shield RX  -> Mega pin 18 (TX1)
#define modemSerial Serial1

#define MY_NUMBER  "+6198662782"  // <-- Change this!

Botletics_modem_LTE modem = Botletics_modem_LTE();

volatile bool buttonPressed = false;
unsigned long lastDebounceTime = 0;
const unsigned long DEBOUNCE_DELAY = 250;

float lastLat = 0, lastLon = 0;
bool hasGPSFix = false;

// ---- ISR ----
void buttonISR() {
  unsigned long now = millis();
  if (now - lastDebounceTime > DEBOUNCE_DELAY) {
    buttonPressed = true;
    lastDebounceTime = now;
  }
}

// ---- Helpers ----
bool checkNetwork() {
  Serial.print(F("Network status: "));
  uint8_t n = modem.getNetworkStatus();
  switch (n) {
    case 0: Serial.println(F("Not registered"));       break;
    case 1: Serial.println(F("Registered (home)"));    break;
    case 2: Serial.println(F("Searching..."));          break;
    case 3: Serial.println(F("Denied"));                break;
    case 4: Serial.println(F("Unknown"));               break;
    case 5: Serial.println(F("Registered (roaming)")); break;
    default: Serial.println(n);                         break;
  }
  return (n == 1 || n == 5);
}

bool checkSIMCard() {
  int8_t pin = modem.getPINStatus();
  Serial.print(F("SIM status: "));
  switch (pin) {
    case SIM_READY: Serial.println(F("Ready"));               return true;
    case SIM_PIN:   Serial.println(F("Needs PIN"));           return false;
    case SIM_PUK:   Serial.println(F("Needs PUK - locked"));  return false;
    case SIM_ERROR: Serial.println(F("Error - SIM missing?")); return false;
    default:        Serial.println(F("Unknown"));             return false;
  }
}

// ---- SMS ----
void sendLocationSMS() {
  Serial.println(F("=== SMS Attempt ==="));

  if (!checkSIMCard()) {
    Serial.println(F("FAIL: SIM card problem."));
    return;
  }

  Serial.println(F("Checking network..."));
  bool registered = false;
  for (int i = 0; i < 10; i++) {
    if (checkNetwork()) { registered = true; break; }
    delay(2000);
  }

  if (!registered) {
    Serial.println(F("FAIL: Not registered after 10 tries."));
    uint8_t rssi = modem.getRSSI();
    Serial.print(F("Signal (RSSI): ")); Serial.print(rssi);
    if      (rssi == 0) Serial.println(F(" (no signal)"));
    else if (rssi < 5)  Serial.println(F(" (very weak)"));
    else if (rssi < 10) Serial.println(F(" (weak)"));
    else if (rssi < 15) Serial.println(F(" (ok)"));
    else                Serial.println(F(" (good)"));
    return;
  }

  char sms[160];
  char latStr[12], lonStr[12];
  dtostrf(lastLat, 1, 6, latStr);
  dtostrf(lastLon, 1, 6, lonStr);

  if (hasGPSFix) {
    snprintf(sms, sizeof(sms),
      "Lat:%s Lon:%s\nmaps.google.com/?q=%s,%s",
      latStr, lonStr, latStr, lonStr);
  } else {
    snprintf(sms, sizeof(sms), "Button pressed but NO GPS FIX yet!");
  }

  Serial.print(F("Sending to ")); Serial.println(MY_NUMBER);
  Serial.print(F("Msg: "));       Serial.println(sms);

  if (modem.sendSMS(MY_NUMBER, sms)) {
    Serial.println(F("SUCCESS: SMS sent!"));
  } else {
    Serial.println(F("FAIL: sendSMS returned false."));
    Serial.println(F("  - Check number format (+1XXXXXXXXXX)"));
    Serial.println(F("  - Does your SIM support SMS on CAT-M1?"));
    Serial.println(F("  - T-Mobile and Hologram SIMs work well"));
  }

  // Re-enable GPS since SMS can disrupt it
  Serial.println(F("Re-enabling GPS..."));
  modem.enableGPS(false);
  delay(500);
  if (modem.enableGPS(true)) {
    Serial.println(F("GPS re-enabled OK."));
  } else {
    Serial.println(F("WARNING: GPS re-enable failed."));
  }

  Serial.println(F("==================="));
}

// ---- Setup ----
void setup() {
  Serial.begin(9600);
  Serial.println(F("SIM7000 GPS Tracker - Starting..."));

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), buttonISR, FALLING);

  pinMode(RST, OUTPUT);
  digitalWrite(RST, HIGH);

  modem.powerOn(PWRKEY);

  modemSerial.begin(115200); // Hardware serial is reliable at 115200

  if (!modem.begin(modemSerial)) {
    Serial.println(F("Couldn't find SIM7000! Press reset after green PWR LED lights up."));
    while (1);
  }
  Serial.println(F("SIM7000 Found!"));

  // Wait for module to settle and flush unsolicited messages
  delay(3000);
  while (modemSerial.available()) modemSerial.read();
  Serial.println(F("Module settled."));

  checkSIMCard();
  checkNetwork();

  // Clean GPS start
  modem.enableGPS(false);
  delay(500);
  if (modem.enableGPS(true)) {
    Serial.println(F("GPS on. Waiting for fix..."));
  } else {
    Serial.println(F("WARNING: Failed to turn on GPS."));
  }

  Serial.println(F("Ready! Press button to SMS your location."));
}

// ---- Loop ----
void loop() {
  float lat, lon, speed, heading, altitude;

  if (modem.getGPS(&lat, &lon, &speed, &heading, &altitude)) {
    lastLat = lat;
    lastLon = lon;
    hasGPSFix = true;

    Serial.println(F("---------------------------"));
    Serial.print(F("Latitude:  ")); Serial.println(lat, 6);
    Serial.print(F("Longitude: ")); Serial.println(lon, 6);
    Serial.print(F("Map: https://www.google.com/maps?q="));
    Serial.print(lat, 6); Serial.print(","); Serial.println(lon, 6);
  } else {
    Serial.println(F("Waiting for GPS fix..."));
  }

  if (buttonPressed) {
    buttonPressed = false;
    sendLocationSMS();
  }

  delay(5000);
}
