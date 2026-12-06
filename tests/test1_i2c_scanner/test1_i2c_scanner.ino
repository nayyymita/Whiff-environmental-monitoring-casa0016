// TEST 1 - I2C scanner (bring-up test, not part of the final project code)
// Purpose: check every I2C sensor is wired correctly before writing any real code.
// Expected addresses: SCD30 = 0x61, SCD40 = 0x62, SGP30 = 0x58
// Wiring (MKR WiFi 1010): SDA = pin 11, SCL = pin 12, sensors on VCC (3.3 V) and GND.
// Open Serial Monitor at 9600 baud.

#include <Wire.h>

void setup() {
  Serial.begin(9600);
  while (!Serial && millis() < 5000);
  Wire.begin();
  Serial.println("I2C scanner starting...");
}

void loop() {
  int found = 0;
  for (byte address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) {
      Serial.print("Found device at 0x");
      if (address < 16) Serial.print("0");
      Serial.println(address, HEX);
      found++;
    }
  }
  if (found == 0) Serial.println("Nothing found - check SDA/SCL and power.");
  Serial.println("----");
  delay(3000);
}
