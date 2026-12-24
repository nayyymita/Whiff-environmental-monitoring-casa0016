// Copy this file to config.h (same folder) and fill it in. config.h is in .gitignore: never commit it.
#pragma once

#define USE_WIFI      1                      // 0 = run without Wi-Fi/MQTT (still works as a purifier)
#define WIFI_SSID     "your-2.4GHz-network"  // eduroam won't work: use the lab IoT network or a phone hotspot
#define WIFI_PASS     "password"
#define WIFI_SSID2    "second-network"     // optional: a second network (e.g. home + lab); delete both lines if not needed
#define WIFI_PASS2    "password"

#define MQTT_HOST     "mqtt.cetools.org"
#define MQTT_PORT     1884                   // 1884 worked on the CASA broker in Dec 2026 (try 1883 if not)
#define MQTT_USER     "username"             // ask the lab for the broker login
#define MQTT_PASSWD   "password"
#define MQTT_TOPIC    "student/CASA0016/whiff/state"

// what each token means (shown on the screen and sent over MQTT)
#define SCENT_NAME_FLOWER "my perfume"
#define SCENT_NAME_BIRD   "air freshener"
