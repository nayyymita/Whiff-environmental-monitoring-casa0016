// TEST 4 - Fan + MOSFET speed test (bring-up test only)
// Wiring: pin 5 -> 220 ohm -> MOSFET gate; 10k gate-to-GND; MOSFET source -> GND;
// fan (-) -> MOSFET drain; fan (+) -> 5 V; diode across the fan (stripe to +5 V).
// Goal: find the LOWEST speed where the fan still starts reliably. Write it down.
// After 2 minutes at 100%, touch the MOSFET - it should be cool or barely warm.

const int FAN_PIN = 5;

void setup() {
  Serial.begin(9600);
  while (!Serial && millis() < 5000);
  pinMode(FAN_PIN, OUTPUT);
}

void loop() {
  for (int duty = 0; duty <= 255; duty += 25) {
    analogWrite(FAN_PIN, duty);
    Serial.print("Fan duty: ");
    Serial.print(duty * 100 / 255);
    Serial.println("%  - is it spinning?");
    delay(4000);
  }
  analogWrite(FAN_PIN, 0);
  Serial.println("Off for 5 s, then repeat.");
  delay(5000);
}
