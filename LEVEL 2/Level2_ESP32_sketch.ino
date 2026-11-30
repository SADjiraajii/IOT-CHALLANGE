/* CHALLENGE Level 2 - Level 1 + PWM (slider) + alarm suhu > 35 C
   Target: ESP32 Arduino core 3.x (default Wokwi)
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
#define PUBLISH_INTERVAL 5000
#define TEMP_LIMIT 35.0

DHT dht(DHT_PIN, DHT22);
WiFiClient espClient;
PubSubClient client(espClient);
String tSuhu, tLed, tStatusLed, tPwm, tAlarm;
unsigned long lastPub = 0;
bool alarmActive = false;

// LED & PWM berbagi GPIO 2: switch ON = 255 (terang penuh), OFF = 0, slider = 0-255
void setLed(int duty) {
  duty = constrain(duty, 0, 255);
  ledcWrite(LED_PIN, duty);
  client.publish(tStatusLed.c_str(), duty > 0 ? "ON" : "OFF", true);
  Serial.println("LED duty = " + String(duty));
}

void callback(char* topic, byte* payload, unsigned int len) {
  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  msg.trim();
  String t = String(topic);
  Serial.println("Terima [" + t + "] " + msg);
  if (t == tLed) {
    if (msg.equalsIgnoreCase("ON"))  setLed(255);
    if (msg.equalsIgnoreCase("OFF")) setLed(0);
  } else if (t == tPwm) {
    setLed(msg.toInt());
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Connect MQTT...");
    String id = "wokwi-" + String(NIM) + "-" + String(random(0xffff), HEX);
    if (client.connect(id.c_str())) {
      Serial.println("OK");
      client.subscribe(tLed.c_str());
      client.subscribe(tPwm.c_str());
      client.publish(tStatusLed.c_str(), "OFF", true);
    } else {
      Serial.println("gagal rc=" + String(client.state()));
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  ledcAttach(LED_PIN, 5000, 8);
  ledcWrite(LED_PIN, 0);
  dht.begin();
  tSuhu      = "iot/" + String(NIM) + "/sensor/suhu";
  tLed       = "iot/" + String(NIM) + "/aktuator/led";
  tStatusLed = "iot/" + String(NIM) + "/status/led";
  tPwm       = "iot/" + String(NIM) + "/aktuator/pwm";
  tAlarm     = "iot/" + String(NIM) + "/alarm/suhu";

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

    if (t > TEMP_LIMIT) {
      String a = String("ALARM: suhu ") + buf + " C > 35 C";
      client.publish(tAlarm.c_str(), a.c_str(), true);
      Serial.println(a);
      alarmActive = true;
    } else if (alarmActive) {
      client.publish(tAlarm.c_str(), "NORMAL", true);
      alarmActive = false;
    }
  }
}
