# Acoustic & Vibration Alert System (Industry 4.0, 26NHOP505 - Option B)

New Horizon College of Engineering, Bengaluru

**Team:**

| Name | USN |
|---|---|
| Sachin Kulappa Shivoor | 1NH24CS178 |
| Nandan Gowda M | 1NH24CS132 |
| Nayana A L | 1NH24CS134 |
| Gokul B C | 1NH24CS034 |

## What it does
A NodeMCU reads a KY-038 sound sensor and an SW-420 vibration sensor. If sound or vibration crosses a threshold, the buzzer and LED turn on immediately. Readings go to a live dashboard over MQTT and to ThingSpeak over HTTP.

## Hardware
NodeMCU ESP8266, KY-038, SW-420, buzzer, LED with resistor. (Wokwi simulation uses an ESP32 with the same code.)

| Part | NodeMCU pin | ESP32 pin (Wokwi) |
|---|---|---|
| KY-038 AO | A0 | GPIO34 |
| SW-420 DO | D5 | GPIO27 |
| Buzzer | D6 | GPIO26 |
| LED | D7 | GPIO25 |

## Task coverage
1. Sensors, buzzer and LED on NodeMCU: `firmware/firmware.ino`
2. MQTT publish every 2 s: topic `<prefix>/data`
3. Local alert in `loop()`, never waits for WiFi or MQTT
4. Control topic `<prefix>/control`: `SILENCE`, `UNSILENCE`, `SOUND_TH=<1-1023>`
5. HTTP log to ThingSpeak every 20 s (limit is 15 s)
6. Dashboard: `dashboard/index.html` (live chart and alert history)

Other topics: `<prefix>/alert` (alert events), `<prefix>/status` (online/offline).

## Setup
1. Install the Arduino IDE, ESP8266 board package and the PubSubClient library.
2. Copy `firmware/secrets_example.h` to `firmware/secrets.h` and fill in your values.
3. Create a free ThingSpeak channel with 3 fields (sound, vibration, alerts) and paste its Write API key.
4. Set the same prefix in `secrets.h` and in `dashboard/index.html`.
5. Upload the sketch, then open `dashboard/index.html` in a browser.

## Why MQTT and HTTP
MQTT is lightweight and pushes data both ways with low delay, so it suits live data and remote commands. HTTP is simple and works with cloud platforms like ThingSpeak, which accept one update every 15 s, so it suits slow periodic logging.

## Answer: why must the local alert work without the network?
The alert protects people and equipment, so it cannot depend on WiFi, the broker or a dashboard, which can fail at any time. Cloud logging only stores records. If a log is late or lost, the history has a gap but nobody is at risk.

## Demo video
(paste link here)
