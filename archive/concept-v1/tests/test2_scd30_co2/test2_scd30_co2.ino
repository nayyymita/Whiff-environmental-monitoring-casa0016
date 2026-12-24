// TEST 2 - SCD30 CO2 / temperature / humidity read test (bring-up test only)
// Library: "Adafruit SCD30" (Library Manager). If the lab gives you an SCD40,
// use the "Sensirion I2C SCD4x" library and its example instead.
// Test: breathe gently on the sensor for 5 s - CO2 should rise within ~10-30 s.

#include <Adafruit_SCD30.h>

Adafruit_SCD30 scd30;

void setup() {
  Serial.begin(9600);
  while (!Serial && millis() < 5000);
  if (!scd30.begin()) {
    Serial.println("SCD30 not found - run Test 1 first.");
    while (1) delay(10);
  }
  Serial.println("SCD30 found. Readings every ~2 s:");
}

void loop() {
  if (scd30.dataReady() && scd30.read()) {
    Serial.print("CO2 (ppm): ");      Serial.print(scd30.CO2, 0);
    Serial.print("  Temp (C): ");     Serial.print(scd30.temperature, 1);
    Serial.print("  Humidity (%): "); Serial.println(scd30.relative_humidity, 1);
  }
  delay(100);
}
