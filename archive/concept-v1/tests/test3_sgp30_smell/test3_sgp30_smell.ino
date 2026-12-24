// TEST 3 - SGP30 smell (TVOC) read test (bring-up test only)
// Library: "Adafruit SGP30 Sensor" (Library Manager).
// Note: the first ~15 readings are fixed (TVOC 0, eCO2 400) while it warms up.
// Test: put a drop of hand sanitiser on a tissue near it - TVOC should jump.
// Also check: is the drawer sensor really an SGP30? If begin() fails, read the chip name.

#include <Wire.h>
#include <Adafruit_SGP30.h>

Adafruit_SGP30 sgp;

void setup() {
  Serial.begin(9600);
  while (!Serial && millis() < 5000);
  if (!sgp.begin()) {
    Serial.println("SGP30 not found - run Test 1 first.");
    while (1) delay(10);
  }
  Serial.println("SGP30 found. Readings every 1 s:");
}

void loop() {
  if (sgp.IAQmeasure()) {
    Serial.print("TVOC (ppb): ");  Serial.print(sgp.TVOC);
    Serial.print("  eCO2 (estimate, not real CO2): "); Serial.println(sgp.eCO2);
  }
  delay(1000);  // SGP30 wants one reading per second
}
