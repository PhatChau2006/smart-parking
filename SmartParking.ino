#include <WiFi.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>
#include <DHT.h>
// Điền Wi-Fi và địa chỉ IP của máy đang chạy HiveMQ.
const char* WIFI_SSID = "YOUR_WIFI_2G4";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* MQTT_HOST = "YOUR_BROKER_LAN_IP";
#define MQTT_PORT 1883
const char* MQTT_USER = "";
const char* MQTT_PASSWORD = "";

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);
Servo servo;
const int dhtPin = 15;
const int buzzerPin = 23;
DHT dht(dhtPin, DHT11);
unsigned long lastTemperature = 0;
float temperatureC = NAN;
bool thermalAlarm = false;
const int triggerPins[3] = {13, 4, 26};
const int echoPins[3] = {14, 27, 16};
const int servoPin = 12;
const int openAngle = 90;
const int closedAngle = 0;
// Ngưỡng khoảng cách theo mô hình thực tế. Phép đo lỗi được đánh dấu là chưa xác định.
const float occupiedDistance = 12.0;
const float emptyDistance = 16.0;
int slots[3] = {-1, -1, -1};
int candidate[3] = {-2, -2, -2};
int stableCount[3] = {0, 0, 0};
unsigned long lastSample = 0;
unsigned long lastConnect = 0;
unsigned long lastWifi = 0;
bool wifiWasConnected = false;
char bootId[20];
unsigned long sequence = 0;

// Nhận lệnh MQTT từ Node-RED và xoay servo đến góc mở hoặc đóng.
void callback(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, "parking/barrier/set") != 0) return;
  String command;
  for (unsigned int i = 0; i < length; i++) command += (char)payload[i];
  if (command != "open" && command != "close") return;
  const int commandedAngle = command == "open" ? openAngle : closedAngle;
  servo.write(commandedAngle);
  Serial.printf("[Servo] GPIO%d: command=%s, target=%d deg\n",servoPin, command.c_str(), commandedAngle);
}

// Thử kết nối một lần để loop còn đọc DHT11 và điều khiển buzzer.
void wifiConnect() {
  Serial.printf("[Wi-Fi] Connecting to %s...\n", WIFI_SSID);
  lastWifi = millis();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// Kết nối HiveMQ, báo ESP32 đang online và đăng ký nhận lệnh servo.
void mqttConnect() {
  Serial.printf("[MQTT] Connecting to %s:%d...\n", MQTT_HOST, MQTT_PORT);
  String clientId = "parking-" + WiFi.macAddress();
  if (mqttClient.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD,"parking/availability", 1, true, "offline")) {
    mqttClient.publish("parking/availability", "online", true);
    Serial.println("[MQTT] Connected");
    mqttClient.subscribe("parking/barrier/set", 1);
  } else {
    Serial.printf("[MQTT] Connection failed (state=%d)\n", mqttClient.state());
  }
}

void setup() {
  Serial.begin(115200);
  snprintf(bootId, sizeof(bootId), "%08lx", (unsigned long)esp_random());
  for (int i = 0; i < 3; i++) {
    pinMode(triggerPins[i], OUTPUT);
    digitalWrite(triggerPins[i], LOW);
    pinMode(echoPins[i], INPUT);
  }
  servo.setPeriodHertz(50);
  servo.attach(servoPin, 500, 2400);
  servo.write(closedAngle);
  Serial.printf("[Servo] GPIO%d: command=close, target=%d deg\n", servoPin, closedAngle);
  WiFi.mode(WIFI_STA);
  wifiConnect();
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);
  dht.begin();
  mqttClient.setSocketTimeout(3);
  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  mqttClient.setCallback(callback);
}

void loop() {
  unsigned long now = millis();
  // Đọc DHT11 mỗi 2 giây và điều khiển còi kể cả khi mất Wi-Fi hoặc MQTT.
  if (now - lastTemperature >= 2000) {
    lastTemperature = now;
    temperatureC = dht.readTemperature();
    const bool valid = !isnan(temperatureC) && temperatureC >= 0 && temperatureC <= 50;
    if (isnan(temperatureC)) {
      Serial.printf("[DHT11] GPIO%d: read failed (NaN)\n", dhtPin);
    } else {
      Serial.printf("[DHT11] GPIO%d: %.1f C (%s)\n", dhtPin, temperatureC,
                    valid ? "valid" : "outside 0-50 C");
    }
    if (valid) {
      if (temperatureC >= 50) thermalAlarm = true;
      else if (temperatureC <= 45) thermalAlarm = false;
    } else thermalAlarm = false;
    digitalWrite(buzzerPin, thermalAlarm ? HIGH : LOW);
    Serial.printf("[Buzzer] GPIO%d: output=%s\n", buzzerPin, thermalAlarm ? "ON" : "OFF");
    // Khi có MQTT, gửi nhiệt độ và trạng thái cảnh báo cho Node-RED.
    if (mqttClient.connected()) {
      char thermalMessage[180];
      if (valid) snprintf(thermalMessage, sizeof(thermalMessage),
        "{\"temperatureC\":%.1f,\"sensorValid\":true,\"alarm\":%s,\"buzzer\":%s}",
        temperatureC, thermalAlarm ? "true" : "false", thermalAlarm ? "true" : "false");
      else snprintf(thermalMessage, sizeof(thermalMessage), "{\"sensorValid\":false}");
      mqttClient.publish("parking/temperature", thermalMessage, false);
    }
  }
  // Kiểm tra Wi-Fi trước khi kết nối lại MQTT và xử lý lệnh đến.
  const wl_status_t wifiStatus = WiFi.status();
  if (wifiStatus != WL_CONNECTED) {
    if (wifiWasConnected) {
      wifiWasConnected = false;
      Serial.printf("[Wi-Fi] Disconnected (status=%d)\n", wifiStatus);
    }
    if (now - lastWifi >= 15000) {
      lastWifi = now;
      Serial.printf("[Wi-Fi] Still disconnected (status=%d). Retrying...\n", wifiStatus);
      WiFi.reconnect();
    }
    return;
  }
  const bool wifiJustConnected = !wifiWasConnected;
  if (wifiJustConnected) {
    wifiWasConnected = true;
    Serial.print("[Wi-Fi] Connected. ESP32 IP: ");
    Serial.println(WiFi.localIP());
  }
  if (!mqttClient.connected() && (wifiJustConnected || now - lastConnect >= 5000)) {
    lastConnect = now;
    mqttConnect();
  }
  mqttClient.loop();
  // Đo khoảng cách ở ba ô đỗ khoảng mỗi giây.
  if (now - lastSample < 1000) return;
  lastSample = now;
  for (int i = 0; i < 3; i++) {
    digitalWrite(triggerPins[i], HIGH);
    delayMicroseconds(10);
    digitalWrite(triggerPins[i], LOW);
    unsigned long duration = pulseIn(echoPins[i], HIGH, 25000);
    float distance = duration * 0.0343 / 2;
    int reading = slots[i];
    if (!duration || distance < 2 || distance > 400) reading = -1;
    else if (distance <= occupiedDistance) reading = 1;
    else if (distance >= emptyDistance) reading = 0;
    // Chỉ cập nhật khi ba lần đọc liên tiếp cho cùng một trạng thái.
    if (reading == candidate[i]) stableCount[i]++;
    else { candidate[i] = reading; stableCount[i] = 1; }
    if (stableCount[i] >= 3) slots[i] = reading;
    const char* slotStatus = slots[i] == 1 ? "occupied" : slots[i] == 0 ? "empty" : "unknown";
    Serial.printf("[HC-SR04 A%d] TRIG=%d ECHO=%d, ", i + 1, triggerPins[i], echoPins[i]);
    if (duration == 0) {
      Serial.print("no echo");
    } else {
      Serial.printf("%.1f cm", distance);
    }
    Serial.printf(", status=%s\n", slotStatus);
    delay(60); // Chờ giữa hai lần phát để các cảm biến ít gây nhiễu cho nhau.
  }
  // Gửi trạng thái ba ô A1–A3 về Node-RED qua MQTT.
  char message[200];
  snprintf(message, sizeof(message),
    "{\"boot\":\"%s\",\"seq\":%lu,\"slots\":[%d,%d,%d]}",
    bootId, sequence++, slots[0], slots[1], slots[2]);
  mqttClient.publish("parking/status", message, false);
}
