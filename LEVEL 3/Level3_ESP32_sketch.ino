/* CHALLENGE Level 3 - Multi-aktuator, mode AUTO/MANUAL
   LED(GPIO2) + PWM, Buzzer(GPIO4), Servo(GPIO13), DHT22(GPIO15)
   Target: ESP32 Arduino core 3.x (default Wokwi)
   Library: PubSubClient, DHT sensor library, ESP32Servo
   GANTI NIM dengan NIM kamu! */
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ESP32Servo.h>

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";
const char* MQTT_SERVER = "broker.emqx.io";
const int   MQTT_PORT = 1883;
const char* NIM = "2410010540";                 // <-- GANTI

#define DHT_PIN    15
#define LED_PIN    2
#define BUZZER_PIN 4
#define SERVO_PIN  13
#define PUBLISH_INTERVAL 5000
#define TEMP_LIMIT 35.0

DHT dht(DHT_PIN, DHT22);
Servo servo;
WiFiClient espClient;
PubSubClient client(espClient);

String tSuhu, tLed, tStLed, tPwm, tAlarm, tMode, tStMode, tBuzzer, tStBuzzer, tServo, tStServo;
unsigned long lastPub = 0;
bool autoMode = true;
bool alarmActive = false;
float lastTemp = NAN;

void pub(const String& topic, const String& msg) {
  client.publish(topic.c_str(), msg.c_str(), true);   // retained
}

void setLed(int duty) {
  duty = constrain(duty, 0, 255);
  ledcWrite(LED_PIN, duty);
  pub(tStLed, duty > 0 ? "ON" : "OFF");
  Serial.println("LED duty = " + String(duty));
}

void setBuzzer(bool on) {
  ledcWriteTone(BUZZER_PIN, on ? 1000 : 0);
  pub(tStBuzzer, on ? "ON" : "OFF");
  Serial.println(String("Buzzer ") + (on ? "ON" : "OFF"));
}

void setServo(int angle) {
  angle = constrain(angle, 0, 180);
  servo.write(angle);
  pub(tStServo, String(angle));
  Serial.println("Servo = " + String(angle) + " derajat");
}

void applyAuto(float t) {
  bool hot = t > TEMP_LIMIT;
  setBuzzer(hot);
  setServo(hot ? 90 : 0);
}

void setMode(bool a) {
  autoMode = a;
  pub(tStMode, a ? "AUTO" : "MANUAL");
  Serial.println(String("Mode: ") + (a ? "AUTO" : "MANUAL"));
  if (a && !isnan(lastTemp)) applyAuto(lastTemp);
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
  } else if (t == tMode) {
    if (msg.equalsIgnoreCase("AUTO"))   setMode(true);
    if (msg.equalsIgnoreCase("MANUAL")) setMode(false);
  } else if (t == tBuzzer) {
    if (autoMode) { Serial.println("Mode AUTO: perintah buzzer diabaikan"); return; }
    setBuzzer(msg.equalsIgnoreCase("ON"));
  } else if (t == tServo) {
    if (autoMode) { Serial.println("Mode AUTO: perintah servo diabaikan"); return; }
    setServo(msg.toInt());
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
      client.subscribe(tMode.c_str());
      client.subscribe(tBuzzer.c_str());
      client.subscribe(tServo.c_str());
      pub(tStMode, autoMode ? "AUTO" : "MANUAL");
      pub(tStLed, "OFF");
      pub(tStBuzzer, "OFF");
      pub(tStServo, "0");
    } else {
      Serial.println("gagal rc=" + String(client.state()));
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  String p = "iot/" + String(NIM) + "/";
  tSuhu = p + "sensor/suhu";     tLed = p + "aktuator/led";   tStLed = p + "status/led";
  tPwm = p + "aktuator/pwm";     tAlarm = p + "alarm/suhu";
  tMode = p + "mode";            tStMode = p + "status/mode";
  tBuzzer = p + "aktuator/buzzer"; tStBuzzer = p + "status/buzzer";
  tServo = p + "aktuator/servo";   tStServo = p + "status/servo";

  ledcAttach(LED_PIN, 5000, 8);
  ledcWrite(LED_PIN, 0);
  ledcAttach(BUZZER_PIN, 2000, 8);
  ledcWriteTone(BUZZER_PIN, 0);
  ESP32PWM::allocateTimer(3);
  servo.setPeriodHertz(50);
  servo.attach(SERVO_PIN, 500, 2400);
  servo.write(0);
  dht.begin();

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
    lastTemp = t;
    char buf[10];
    dtostrf(t, 4, 1, buf);
    client.publish(tSuhu.c_str(), buf);
    Serial.println(String("Suhu terkirim: ") + buf + " C");

    if (t > TEMP_LIMIT) {
      String a = String("ALARM: suhu ") + buf + " C > 35 C";
      pub(tAlarm, a);
      Serial.println(a);
      alarmActive = true;
    } else if (alarmActive) {
      pub(tAlarm, "NORMAL");
      alarmActive = false;
    }
    if (autoMode) applyAuto(t);
  }
}
