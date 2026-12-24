// TEST 5 - WiFi + MQTT "hello" test (bring-up test only)
// Libraries: "WiFiNINA" and "ArduinoMqttClient" (Library Manager).
// Put your WiFi and broker details in arduino_secrets.h (never commit that file).
// Check with an MQTT viewer (e.g. MQTT Explorer) that the message arrives.

#include <WiFiNINA.h>
#include <ArduinoMqttClient.h>
#include "arduino_secrets.h"

WiFiClient wifiClient;
MqttClient mqttClient(wifiClient);

const char topic[] = "student/CASA0016/YOUR_NAME/test";   // change YOUR_NAME

void setup() {
  Serial.begin(9600);
  while (!Serial && millis() < 5000);

  Serial.print("Connecting to WiFi: ");
  Serial.println(SECRET_SSID);
  while (WiFi.begin(SECRET_SSID, SECRET_PASS) != WL_CONNECTED) {
    Serial.print(".");
    delay(3000);
  }
  Serial.println("\nWiFi connected.");

  mqttClient.setUsernamePassword(SECRET_MQTT_USER, SECRET_MQTT_PASS);
  if (!mqttClient.connect(SECRET_MQTT_BROKER, SECRET_MQTT_PORT)) {
    Serial.print("MQTT failed, error = ");
    Serial.println(mqttClient.connectError());
    while (1) delay(10);
  }
  Serial.println("MQTT connected.");
}

void loop() {
  mqttClient.poll();
  mqttClient.beginMessage(topic);
  mqttClient.print("hello from MKR, millis=");
  mqttClient.print(millis());
  mqttClient.endMessage();
  Serial.println("Sent a message.");
  delay(10000);
}
