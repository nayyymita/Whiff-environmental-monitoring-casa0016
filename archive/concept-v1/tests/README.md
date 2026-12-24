# Bring-up tests

Run in order. Each checks one part on its own before anything is combined.

| Test | Checks | Pass when |
|---|---|---|
| test1_i2c_scanner | I2C wiring | Shows 0x61 (SCD30) and 0x58 (SGP30) |
| test2_scd30_co2 | CO2 sensor | Breathing on it raises CO2 |
| test3_sgp30_smell | Smell sensor | A sanitiser tissue makes TVOC jump |
| test4_fan_mosfet | Fan + MOSFET | Speed changes; lowest working speed noted |
| test5_wifi_mqtt_hello | WiFi + MQTT | Message appears in MQTT Explorer |

Test 5 needs `arduino_secrets.h`: copy `arduino_secrets_TEMPLATE.h`, rename it and fill it in. It is git-ignored.

These sketches were AI-assisted (see ../AI-USE.md).
