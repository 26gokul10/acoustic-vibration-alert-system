/* Acoustic & Vibration Alert System - Industry 4.0 (26NHOP505), Option B
   Board : NodeMCU ESP8266 (also compiles for ESP32, used for Wokwi)
   Sensors: KY-038 (sound), SW-420 (vibration), buzzer + LED
   MQTT  : real-time data, alert events, control commands
   HTTP  : periodic logging to ThingSpeak (rate limit 15 s, we use 20 s)
   The local alert never waits for WiFi or MQTT. */
#include <PubSubClient.h>
#include "secrets.h"
#ifdef ESP32
  #include <WiFi.h>
  #include <HTTPClient.h>
  const int SOUND_PIN = 34, VIB_PIN = 27, BUZZER_PIN = 26, LED_PIN = 25;
  #define ADC_MAX 4095
#else
  #include <ESP8266WiFi.h>
  #include <ESP8266HTTPClient.h>
  const int SOUND_PIN = A0, VIB_PIN = D5, BUZZER_PIN = D6, LED_PIN = D7;
  #define ADC_MAX 1023
#endif

const char* MQTT_HOST = "broker.hivemq.com";
const int   MQTT_PORT = 1883;
const unsigned long PUBLISH_MS = 2000;   // MQTT data interval
const unsigned long HTTP_MS    = 20000;  // ThingSpeak needs >= 15 s
const unsigned long VIB_HOLD_MS = 1000;  // vibration keeps alert on this long
const unsigned long SILENCE_MS  = 30000; // silence lasts 30 s, then re-arms
const int VIB_ACTIVE = HIGH;             // flip to LOW if your module is inverted

WiFiClient net, httpNet;
PubSubClient mqtt(net);
String tData, tAlert, tStatus, tControl;

int  soundThreshold = 300;               // 0-1023 scale, changeable over MQTT
int  soundLevel = 0;
bool alertActive = false, silenced = false, lastVib = false;
unsigned long lastVibMs = 0, silencedAt = 0, lastPub = 0, lastHttp = 0;
unsigned long lastWifi = 0, lastMqtt = 0;
int  vibMqtt = 0, vibHttp = 0, alertCount = 0;

void pollVib() {
  bool v = (digitalRead(VIB_PIN) == VIB_ACTIVE);
  if (v && !lastVib) { vibMqtt++; vibHttp++; lastVibMs = millis(); }
  lastVib = v;
}

int readSound() {                        // peak-to-peak over 30 ms
  int mn = ADC_MAX, mx = 0;
  unsigned long t = millis();
  while (millis() - t < 30) {
    int v = analogRead(SOUND_PIN);
    if (v < mn) mn = v;
    if (v > mx) mx = v;
    pollVib();
  }
  return (long)(mx - mn) * 1023 / ADC_MAX;
}

void onControl(char* topic, byte* payload, unsigned int len) {
  String m; for (unsigned int i = 0; i < len; i++) m += (char)payload[i];
  m.trim(); m.toUpperCase();
  if (m == "SILENCE")        { silenced = true; silencedAt = millis(); }
  else if (m == "UNSILENCE") { silenced = false; }
  else if (m.startsWith("SOUND_TH=")) {
    int v = m.substring(9).toInt();
    if (v >= 1 && v <= 1023) soundThreshold = v;
  }
}

void publishData() {
  char b[140];
  snprintf(b, sizeof(b),
    "{\"sound\":%d,\"vib\":%d,\"alert\":%d,\"silenced\":%d,\"th\":%d,\"alerts\":%d}",
    soundLevel, vibMqtt, alertActive, silenced, soundThreshold, alertCount);
  mqtt.publish(tData.c_str(), b);
  vibMqtt = 0;
}

void publishAlert(bool bySound, bool byVib) {
  char b[100];
  snprintf(b, sizeof(b), "{\"type\":\"%s\",\"sound\":%d,\"th\":%d}",
    (bySound && byVib) ? "both" : bySound ? "sound" : "vibration",
    soundLevel, soundThreshold);
  mqtt.publish(tAlert.c_str(), b);
}

void httpLog() {
  HTTPClient http;
  String url = String("http://api.thingspeak.com/update?api_key=") + THINGSPEAK_KEY +
    "&field1=" + soundLevel + "&field2=" + vibHttp + "&field3=" + alertCount;
  http.begin(httpNet, url);
  int code = http.GET();
  Serial.printf("HTTP log -> %d\n", code);
  http.end();
  vibHttp = 0;
}

void networkTask(unsigned long now) {    // never blocks, never touches the alert
  if (WiFi.status() != WL_CONNECTED) {
    if (now - lastWifi > 15000) { lastWifi = now; WiFi.begin(WIFI_SSID, WIFI_PASS); }
    return;
  }
  if (!mqtt.connected()) {
    if (now - lastMqtt > 5000) {
      lastMqtt = now;
      String id = "alert-" + String(random(0xffff), HEX);
      if (mqtt.connect(id.c_str(), NULL, NULL, tStatus.c_str(), 0, true, "offline")) {
        mqtt.publish(tStatus.c_str(), "online", true);
        mqtt.subscribe(tControl.c_str());
      }
    }
  } else {
    mqtt.loop();
    if (now - lastPub >= PUBLISH_MS) { lastPub = now; publishData(); }
  }
  if (now - lastHttp >= HTTP_MS) { lastHttp = now; httpLog(); }
}

void setup() {
  Serial.begin(115200);
  pinMode(VIB_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  String p = String(TOPIC_PREFIX);
  tData = p + "/data"; tAlert = p + "/alert";
  tStatus = p + "/status"; tControl = p + "/control";
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onControl);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);      // no waiting here
}

void loop() {
  unsigned long now = millis();
  soundLevel = readSound();
  bool bySound = soundLevel > soundThreshold;
  bool byVib = (lastVibMs > 0) && (now - lastVibMs < VIB_HOLD_MS);
  bool cond = bySound || byVib;

  if (cond && !alertActive) {            // new alert event
    alertActive = true; alertCount++;
    if (mqtt.connected()) publishAlert(bySound, byVib);
  }
  if (!cond) alertActive = false;
  if (silenced && now - silencedAt > SILENCE_MS) silenced = false;

  bool out = alertActive && !silenced;   // local alert, no network involved
  digitalWrite(BUZZER_PIN, out);
  digitalWrite(LED_PIN, out);

  networkTask(now);
}
