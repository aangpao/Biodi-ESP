#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>

namespace {

constexpr char kWifiSsid[] = "M19";
constexpr char kWifiPassword[] = "ABDRAZAK17";
constexpr char kMqttServer[] = "mqtt.flespi.io";
constexpr uint16_t kMqttPort = 1883;
constexpr char kMqttUsername[] = "";
constexpr char kMqttPassword[] = "";
constexpr char kMqttTopic[] = "sensor/data";
constexpr char kMqttClientId[] = "esp32-sensor-dummy";
constexpr uint32_t kReconnectIntervalMs = 5000;
constexpr uint32_t kPublishIntervalMs = 10000;
constexpr size_t kPayloadBufferSize = 512;

WiFiClient networkClient;
PubSubClient mqttClient(networkClient);
uint32_t lastWifiReconnectAt = 0;
uint32_t lastMqttReconnectAt = 0;
uint32_t lastPublishAt = 0;
bool attemptedMqttConnection = false;

void maintainWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  const uint32_t now = millis();
  if (now - lastWifiReconnectAt >= kReconnectIntervalMs) {
    Serial.println("[WiFi] Mencoba menghubungkan kembali.");
    WiFi.reconnect();
    lastWifiReconnectAt = now;
  }
}

void maintainMqtt() {
  if (mqttClient.connected()) {
    mqttClient.loop();
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  const uint32_t now = millis();
  if (attemptedMqttConnection &&
      now - lastMqttReconnectAt < kReconnectIntervalMs) {
    return;
  }
  attemptedMqttConnection = true;
  lastMqttReconnectAt = now;

  Serial.print("[MQTT] Menghubungkan ke ");
  Serial.println(kMqttServer);
  const bool hasUsername = kMqttUsername[0] != '\0';
  const bool connected =
      hasUsername
          ? mqttClient.connect(kMqttClientId, kMqttUsername, kMqttPassword)
          : mqttClient.connect(kMqttClientId);
  if (connected) {
    Serial.println("[MQTT] Terhubung.");
  } else {
    Serial.print("[MQTT] Gagal, state=");
    Serial.println(mqttClient.state());
  }
}

void publishDummyTelemetry() {
  const uint32_t now = millis();
  if (!mqttClient.connected() || now - lastPublishAt < kPublishIntervalMs) {
    return;
  }

  JsonDocument document;
  document["sensor_period_start_wita"] = nullptr;
  document["sensor_period_end_wita"] = nullptr;
  document["recorded_at_wita"] = nullptr;
  document["uploaded_at_wita"] = nullptr;
  document["sensor_timestamp_valid"] = false;
  document["recorded_timestamp_valid"] = false;
  document["uploaded_timestamp_valid"] = false;
  document["uptime_start_ms"] = lastPublishAt;
  document["uptime_end_ms"] = now;
  document["sample_count"] = 10;

  document["temperature_c"] = 28.5;
  document["pressure_kpa"] = 101.3;
  document["flow_rate_avg_l_min"] = 1.25;
  document["flow_volume_interval_l"] = 0.21;
  document["flow_volume_total_l"] = 12.75;
  document["flow_pulses_interval"] = 42;
  document["gas_calibration_ready"] = true;
  document["mq135_ppm_avg"] = 415.0;
  document["mq4_ppm_avg"] = 125.0;

  char payload[kPayloadBufferSize];
  const size_t payloadLength =
      serializeJson(document, payload, sizeof(payload));
  if (payloadLength == 0 || payloadLength >= sizeof(payload)) {
    Serial.println("[MQTT] Gagal membuat payload dummy.");
    lastPublishAt = now;
    return;
  }

  lastPublishAt = now;
  if (mqttClient.publish(kMqttTopic, payload)) {
    Serial.print("[MQTT] Data dummy terkirim ke ");
    Serial.println(kMqttTopic);
    Serial.println(payload);
  } else {
    Serial.println("[MQTT] Publish data dummy gagal.");
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(kWifiSsid, kWifiPassword);
  lastWifiReconnectAt = millis();
  Serial.println("[WiFi] Memulai koneksi.");

  mqttClient.setServer(kMqttServer, kMqttPort);
  mqttClient.setBufferSize(kPayloadBufferSize);
  mqttClient.setSocketTimeout(1);
}

void loop() {
  maintainWiFi();
  maintainMqtt();
  publishDummyTelemetry();
}
