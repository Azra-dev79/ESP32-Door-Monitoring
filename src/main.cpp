#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>

#define PIR_PIN       27
#define SERVO_PIN     18
#define GREEN_LED     14
#define RED_LED       25
#define BUZZER_PIN    26

const char* ssid = "Wokwi-GUEST";
const char* password = "";

const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;
const char* mqtt_topic = "esp32/pintu/monitoring/cainala76";

WiFiClient espClient;
PubSubClient client(espClient);

// =============================
// SERVO LEDC
// =============================
const int SERVO_CHANNEL = 2;
const int SERVO_FREQ = 50;
const int SERVO_RESOLUTION = 16;

bool suspiciousState = false;

unsigned long lastMotionTime = 0;
unsigned long lastPublishTime = 0;

const unsigned long safeDelay = 5000;
const unsigned long publishInterval = 1000;

String statusText = "AMAN";
String pirStatus = "TIDAK ADA";

int servoAngle = 0;

// =============================
// SERVO
// =============================
void setupServo() {
  ledcSetup(SERVO_CHANNEL, SERVO_FREQ, SERVO_RESOLUTION);
  ledcAttachPin(SERVO_PIN, SERVO_CHANNEL);
}

void setServoAngle(int angle) {

  servoAngle = angle;

  int pulseWidth = map(angle, 0, 180, 500, 2500);

  int duty = map(
    pulseWidth,
    500,
    2500,
    1638,
    8192
  );

  ledcWrite(SERVO_CHANNEL, duty);
}

// =============================
// BUZZER
// =============================
void alarmOn() {
  tone(BUZZER_PIN, 1000);
}

void alarmOff() {
  noTone(BUZZER_PIN);
}

// =============================
// WIFI
// =============================
void connectWiFi() {

  Serial.print("Menghubungkan WiFi");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi terhubung");
  Serial.print("IP : ");
  Serial.println(WiFi.localIP());
}

// =============================
// MQTT
// =============================
void reconnectMQTT() {

  while (!client.connected()) {

    Serial.print("Menghubungkan MQTT...");

    String clientId =
      "ESP32Door-" +
      String(random(0xffff), HEX);

    if (client.connect(clientId.c_str())) {

      Serial.println("TERHUBUNG");

    } else {

      Serial.print("Gagal RC=");
      Serial.println(client.state());

      delay(2000);
    }
  }
}

// =============================
// MQTT Publish
// =============================
void publishStatus() {

  String payload = "{";

  payload += "\"status\":\"" + statusText + "\",";
  payload += "\"pir\":\"" + pirStatus + "\",";
  payload += "\"servo\":" + String(servoAngle) + ",";
  payload += "\"greenLed\":\"" +
             String(digitalRead(GREEN_LED) ? "ON" : "OFF") +
             "\",";
  payload += "\"redLed\":\"" +
             String(digitalRead(RED_LED) ? "ON" : "OFF") +
             "\",";
  payload += "\"buzzer\":\"" +
             String(suspiciousState ? "ON" : "OFF") +
             "\"";

  payload += "}";

  client.publish(
    mqtt_topic,
    payload.c_str()
  );

  Serial.println(payload);
}

// =============================
// SETUP
// =============================
void setup() {

  Serial.begin(115200);

  pinMode(PIR_PIN, INPUT);

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  setupServo();

  // Kondisi awal
  setServoAngle(0);

  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(RED_LED, LOW);

  alarmOff();

  connectWiFi();

  client.setServer(
    mqtt_server,
    mqtt_port
  );

  Serial.println();
  Serial.println("======================");
  Serial.println("SISTEM MONITORING PINTU");
  Serial.println("======================");
}

// =============================
// LOOP
// =============================
void loop() {

  if (!client.connected()) {
    reconnectMQTT();
  }

  client.loop();

  int motion = digitalRead(PIR_PIN);

  // =========================
  // GERAKAN TERDETEKSI
  // =========================
  if (motion == HIGH) {

    lastMotionTime = millis();

    pirStatus = "TERDETEKSI";

    if (!suspiciousState) {

      suspiciousState = true;

      statusText = "MENCURIGAKAN";

      setServoAngle(90);

      digitalWrite(GREEN_LED, LOW);
      digitalWrite(RED_LED, HIGH);

      alarmOn();

      Serial.println("GERAKAN TERDETEKSI");
      Serial.println("STATUS MENCURIGAKAN");
    }
  }

  // =========================
  // KEMBALI AMAN
  // =========================
  if (
    suspiciousState &&
    millis() - lastMotionTime >= safeDelay
  ) {

    suspiciousState = false;

    statusText = "AMAN";
    pirStatus = "TIDAK ADA";

    setServoAngle(0);

    digitalWrite(GREEN_LED, HIGH);
    digitalWrite(RED_LED, LOW);

    alarmOff();

    Serial.println("KEMBALI AMAN");
  }

  // =========================
  // PUBLISH MQTT
  // =========================
  if (
    millis() - lastPublishTime >= publishInterval
  ) {

    lastPublishTime = millis();

    publishStatus();
  }

  delay(100);
}