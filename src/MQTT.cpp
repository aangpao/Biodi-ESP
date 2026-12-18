#include "mqtt_functions.h"

#include "secrets.h"
#include "telemetry_queue.h"
#include "wifi_functions.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <sys/time.h>

namespace {

constexpr uint32_t kMqttReconnectIntervalMs = 5000;
constexpr uint32_t kMqttPublishIntervalMs = 1000;
constexpr size_t kMqttPayloadBufferSize = 2048;
constexpr uint16_t kMqttPacketBufferSize = 2048;
constexpr char kMqttTopic[] = "sensor/data";

WiFiClient networkClient;
PubSubClient mqttClient(networkClient);
uint32_t lastReconnectAt = 0;
uint32_t lastPublishAt = 0;
bool attemptedMqttConnection = false;

double getValidEpoch() {
  timeval timestamp;
  if (gettimeofday(&timestamp, nullptr) != 0 || timestamp.tv_sec < 1704067200) {
    return 0.0;
  }
  return static_cast<double>(timestamp.tv_sec) +
         static_cast<double>(timestamp.tv_usec) / 1000000.0;
}

void assignEpochTimestamp(JsonDocument& document, const char* field,
                          double epochSeconds, char* formattedTimestamp,
                          size_t bufferSize) {
  if (epochSeconds > 0.0) {
    const int length =
        snprintf(formattedTimestamp, bufferSize, "%.6f", epochSeconds);
    if (length > 0 && static_cast<size_t>(length) < bufferSize) {
      document[field] = serialized(formattedTimestamp);
    } else {
      document[field] = nullptr;
    }
  } else {
    document[field] = nullptr;
  }
}

void assignFiniteValue(JsonDocument& document, const char* field,
                       float value) {
  if (isfinite(value)) {
    document[field] = value;
  } else {
    document[field] = nullptr;
  }
}

void assignAnalogMethod(JsonDocument& document, const char* sensorName,
                        const char* method,
                        const AnalogMethodReading& reading,
                        const char* resultName) {
  char fieldName[64];
  snprintf(fieldName, sizeof(fieldName), "%s_%s_voltage_v_avg", sensorName,
           method);
  assignFiniteValue(document, fieldName, reading.voltageV);

  snprintf(fieldName, sizeof(fieldName), "%s_%s_%s_avg", sensorName, method,
           resultName);
  assignFiniteValue(document, fieldName, reading.derivedValue);
}

void assignAnalogSensor(JsonDocument& document, const char* sensorName,
                        const AnalogSensorReading& reading,
                        const char* resultName) {
  char fieldName[64];
  snprintf(fieldName, sizeof(fieldName), "%s_adc_raw_avg", sensorName);
  assignFiniteValue(document, fieldName, reading.adcRaw);
  assignAnalogMethod(document, sensorName, "raw", reading.raw, resultName);
  assignAnalogMethod(document, sensorName, "lut", reading.lut, resultName);
  assignAnalogMethod(document, sensorName, "analog_read_millivolts",
                     reading.analogReadMilliVolts, resultName);
}

}  // namespace

void beginMqtt() {
  mqttClient.setServer(AppSecrets::kMqttServer, AppSecrets::kMqttPort);
  mqttClient.setBufferSize(kMqttPacketBufferSize);
  mqttClient.setSocketTimeout(1);
}

void maintainMqtt() {
  if (mqttClient.connected()) {
    mqttClient.loop();
    return;
  }
  if (!isWiFiConnected()) {
    return;
  }

  const uint32_t now = millis();
  if (attemptedMqttConnection &&
      now - lastReconnectAt < kMqttReconnectIntervalMs) {
    return;
  }
  attemptedMqttConnection = true;
  lastReconnectAt = now;

  Serial.print("[MQTT] Menghubungkan ke ");
  Serial.println(AppSecrets::kMqttServer);
  const String clientId = "ESP32-Pro-" + WiFi.macAddress();
  const bool hasToken = AppSecrets::kMqttToken[0] != '\0';
  const bool connected =
      hasToken ? mqttClient.connect(clientId.c_str(), AppSecrets::kMqttToken,
                                    "")
               : mqttClient.connect(clientId.c_str());
  if (connected) {
    Serial.println("[MQTT] Terhubung.");
  } else {
    Serial.print("[MQTT] Gagal, state=");
    Serial.println(mqttClient.state());
  }
}

void publishQueuedTelemetry() {
  if (!mqttClient.connected()) {
    return;
  }

  const uint32_t now = millis();
  if (now - lastPublishAt < kMqttPublishIntervalMs) {
    return;
  }

  TelemetryBatch batch;
  if (!peekTelemetryBatch(batch)) {
    return;
  }

  JsonDocument document;
  char formattedTimestamps[4][32];
  document["ident"] = AppSecrets::kDeviceIdent;
  assignEpochTimestamp(document, "time.start_recording",
                       batch.sensorStartEpoch, formattedTimestamps[0],
                       sizeof(formattedTimestamps[0]));
  assignEpochTimestamp(document, "time.end_recording", batch.sensorEndEpoch,
                       formattedTimestamps[1],
                       sizeof(formattedTimestamps[1]));
  assignEpochTimestamp(document, "time.Recorded", batch.recordedAtEpoch,
                       formattedTimestamps[2],
                       sizeof(formattedTimestamps[2]));
  const double uploadedAtEpoch = getValidEpoch();
  assignEpochTimestamp(document, "time.UploadedMqtt", uploadedAtEpoch,
                       formattedTimestamps[3],
                       sizeof(formattedTimestamps[3]));

  document["etc.uptime_start_ms"] = batch.uptimeStartMs;
  document["etc.uptime_end_ms"] = batch.uptimeEndMs;
  document["etc.sample_count"] = batch.sampleCount;

  if (batch.temperatureValid) {
    document["sensors.temp_c"] = batch.temperatureC;
  } else {
    document["sensors.temp_c"] = nullptr;
  }
  assignFiniteValue(document, "sensors.press_kpa",
                    batch.mpx5010dp.analogReadMilliVolts.derivedValue);
  document["sensors.flow_rate_avg_l_min"] = batch.flowRateLPerMin;
  document["sensors.flow_volume_interval_l"] = batch.flowVolumeIntervalL;
  document["sensors.flow_volume_total_l"] = batch.flowVolumeTotalL;
  document["sensors.flow_pulses_interval"] = batch.flowPulses;
  assignFiniteValue(document, "sensors.mq135_ppm",
                    batch.mq135.analogReadMilliVolts.derivedValue);
  assignFiniteValue(document, "sensors.mq4_ppm",
                    batch.mq4.analogReadMilliVolts.derivedValue);

  assignAnalogSensor(document, "mpx5010dp", batch.mpx5010dp, "pressure_kpa");
  assignAnalogSensor(document, "mq135", batch.mq135, "ppm");
  assignAnalogSensor(document, "mq4", batch.mq4, "ppm");

  char payload[kMqttPayloadBufferSize];
  const size_t requiredPayloadLength = measureJson(document);
  if (requiredPayloadLength >= sizeof(payload)) {
    Serial.printf(
        "[MQTT] Payload terlalu besar (%u byte; buffer %u); batch tetap di "
        "antrean.\n",
        static_cast<unsigned>(requiredPayloadLength),
        static_cast<unsigned>(sizeof(payload)));
    lastPublishAt = now;
    return;
  }

  const size_t payloadLength =
      serializeJson(document, payload, sizeof(payload));
  if (payloadLength != requiredPayloadLength) {
    Serial.println("[MQTT] Gagal membuat payload; batch tetap di antrean.");
    lastPublishAt = now;
    return;
  }

  lastPublishAt = now;
  Serial.print("[MQTT] Payload: ");
  Serial.println(payload);
  if (!mqttClient.publish(kMqttTopic, payload)) {
    Serial.println("[MQTT] Publish gagal; batch tetap di antrean.");
    return;
  }

  removeTelemetryBatch();
  Serial.printf(
      "[MQTT] Batch terkirim (QoS 0, %u byte); antrean tersisa: %lu\n",
      static_cast<unsigned>(payloadLength),
      static_cast<unsigned long>(getTelemetryQueueSize()));
}
