/* CHALLENGE Level 1 - ESP32 (Wokwi) + DHT22 + LED + MQTT EMQX
   Library: PubSubClient, DHT sensor library
   GANTI NIM dengan NIM kamu! */
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";
const char* MQTT_SERVER = "broker.emqx.io";
const int   MQTT_PORT = 1883;
const char* NIM = "2410010540";                 // <-- GANTI

#define DHT_PIN 15
#define LED_PIN 2
#define PUBLISH_INTERVAL 5000            // 5 detik

DHT dht(DHT_PIN, DHT22);
WiFiClient espClient;
PubSubClient client(espClient);
String tSuhu, tLed, tStatusLed;
unsigned long lastPub = 0;

void publishStatusLed(bool on) {
  client.publish(tStatusLed.c_str(), on ? "ON" : "OFF", true);  // retained
  Serial.println(String("Status LED terkirim: ") + (on ? "ON" : "OFF"));
}

void callback(char* topic, byte* payload, unsigned int len) {
  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  msg.trim();
  Serial.println("Terima [" + String(topic) + "] " + msg);
  if (String(topic) == tLed) {
    if (msg.equalsIgnoreCase("ON"))  { digitalWrite(LED_PIN, HIGH); publishStatusLed(true); }
    if (msg.equalsIgnoreCase("OFF")) { digitalWrite(LED_PIN, LOW);  publishStatusLed(false); }
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Connect MQTT...");
    String id = "wokwi-" + String(NIM) + "-" + String(random(0xffff), HEX);
    if (client.connect(id.c_str())) {
      Serial.println("OK");
      client.subscribe(tLed.c_str());
      publishStatusLed(digitalRead(LED_PIN));
    } else {
      Serial.println("gagal rc=" + String(client.state()));
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  dht.begin();
  tSuhu      = "iot/" + String(NIM) + "/sensor/suhu";
  tLed       = "iot/" + String(NIM) + "/aktuator/led";
  tStatusLed = "iot/" + String(NIM) + "/status/led";

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nWiFi OK");
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) reconnect();
  client.loop();
  if (millis() - lastPub >= PUBLISH_INTERVAL) {
    lastPub = millis();
    float t = dht.readTemperature();
    if (isnan(t)) { Serial.println("DHT22 gagal dibaca"); return; }
    char buf[10];
    dtostrf(t, 4, 1, buf);
    client.publish(tSuhu.c_str(), buf);
    Serial.println(String("Suhu terkirim: ") + buf + " C");
  }
}
