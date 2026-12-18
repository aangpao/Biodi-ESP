#include <Arduino.h>
#include <sys/time.h>

#include "mqtt_functions.h"
#include "sensor_readings.h"
#include "telemetry_queue.h"
#include "wifi_functions.h"

namespace {

constexpr uint32_t kBatchSampleCount = 10;

struct MethodAccumulator {
  float voltageTotal = 0.0f;
  float resultTotal = 0.0f;
  uint32_t voltageCount = 0;
  uint32_t resultCount = 0;
};

struct AnalogAccumulator {
  float adcRawTotal = 0.0f;
  uint32_t adcRawCount = 0;
  MethodAccumulator raw;
  MethodAccumulator lut;
  MethodAccumulator analogReadMilliVolts;
};

struct BatchAccumulator {
  TelemetryBatch batch;
  AnalogAccumulator mpx5010dp;
  AnalogAccumulator mq135;
  AnalogAccumulator mq4;
  float temperatureTotal = 0.0f;
  float flowRateTotal = 0.0f;
  uint32_t temperatureCount = 0;
};

BatchAccumulator accumulator;
uint32_t previousFlowPulses = 0;

double getValidEpoch() {
  timeval timestamp;
  if (gettimeofday(&timestamp, nullptr) != 0 || timestamp.tv_sec < 1704067200) {
    return 0.0;
  }
  return static_cast<double>(timestamp.tv_sec) +
         static_cast<double>(timestamp.tv_usec) / 1000000.0;
}

void startBatchSample(uint32_t uptimeMs, double epoch) {
  if (accumulator.batch.sampleCount == 0) {
    accumulator.batch.uptimeStartMs = uptimeMs;
    accumulator.batch.sensorStartEpoch = epoch;
  }
  accumulator.batch.uptimeEndMs = uptimeMs;
  accumulator.batch.sensorEndEpoch = epoch;
  accumulator.batch.recordedAtEpoch = epoch;
  ++accumulator.batch.sampleCount;
}

void accumulateValue(float value, float& total, uint32_t& count) {
  if (isfinite(value)) {
    total += value;
    ++count;
  }
}

void accumulateMethod(const AnalogMethodReading& reading,
                      MethodAccumulator& total) {
  accumulateValue(reading.voltageV, total.voltageTotal, total.voltageCount);
  accumulateValue(reading.derivedValue, total.resultTotal, total.resultCount);
}

void accumulateAnalog(const AnalogSensorReading& reading,
                      AnalogAccumulator& total) {
  accumulateValue(reading.adcRaw, total.adcRawTotal, total.adcRawCount);
  accumulateMethod(reading.raw, total.raw);
  accumulateMethod(reading.lut, total.lut);
  accumulateMethod(reading.analogReadMilliVolts, total.analogReadMilliVolts);
}

void assignAverage(float total, uint32_t count, float& average) {
  if (count > 0) {
    average = total / count;
  }
}

void finishMethod(const MethodAccumulator& total,
                  AnalogMethodReading& average) {
  assignAverage(total.voltageTotal, total.voltageCount, average.voltageV);
  assignAverage(total.resultTotal, total.resultCount, average.derivedValue);
}

void finishAnalog(const AnalogAccumulator& total,
                  AnalogSensorReading& average) {
  assignAverage(total.adcRawTotal, total.adcRawCount, average.adcRaw);
  finishMethod(total.raw, average.raw);
  finishMethod(total.lut, average.lut);
  finishMethod(total.analogReadMilliVolts,
               average.analogReadMilliVolts);
}

void accumulateSensorReadings(const SensorSnapshot& readings) {
  const uint32_t uptimeMs = millis();
  startBatchSample(uptimeMs, getValidEpoch());

  if (readings.temperatureValid) {
    accumulator.temperatureTotal += readings.temperatureC;
    ++accumulator.temperatureCount;
  }
  accumulator.flowRateTotal += readings.flowRateLPerMin;
  accumulator.batch.flowVolumeIntervalL += readings.flowVolumeIntervalL;
  accumulator.batch.flowVolumeTotalL = readings.flowVolumeTotalL;
  accumulateAnalog(readings.mpx5010dp, accumulator.mpx5010dp);
  accumulateAnalog(readings.mq135, accumulator.mq135);
  accumulateAnalog(readings.mq4, accumulator.mq4);

  const uint32_t pulseDelta =
      readings.flowPulsesTotal >= previousFlowPulses
          ? readings.flowPulsesTotal - previousFlowPulses
          : readings.flowPulsesTotal;
  accumulator.batch.flowPulses += pulseDelta;
  previousFlowPulses = readings.flowPulsesTotal;

}

void printBatch(const TelemetryBatch& batch);

void finishBatch() {
  TelemetryBatch& batch = accumulator.batch;
  if (accumulator.temperatureCount > 0) {
    batch.temperatureC =
        accumulator.temperatureTotal / accumulator.temperatureCount;
    batch.temperatureValid = true;
  }
  batch.flowRateLPerMin = accumulator.flowRateTotal / batch.sampleCount;
  finishAnalog(accumulator.mpx5010dp, batch.mpx5010dp);
  finishAnalog(accumulator.mq135, batch.mq135);
  finishAnalog(accumulator.mq4, batch.mq4);
  batch.recordedAtEpoch = getValidEpoch();

  if (enqueueTelemetryBatch(batch)) {
    Serial.printf("[QUEUE] Penuh; membuang batch tertua. Total terbuang: %lu\n",
                  static_cast<unsigned long>(getTelemetryDroppedCount()));
  }
  printBatch(batch);
  Serial.printf("[QUEUE] Batch siap (%lu sampel), antrean: %lu/%u\n",
                static_cast<unsigned long>(batch.sampleCount),
                static_cast<unsigned long>(getTelemetryQueueSize()),
                static_cast<unsigned>(kTelemetryQueueCapacity));
  accumulator = BatchAccumulator{};
}

void printBatch(const TelemetryBatch& batch) {
  Serial.printf("Rata-rata %lu detik | Suhu: ",
                static_cast<unsigned long>(batch.sampleCount));
  if (batch.temperatureValid) {
    Serial.printf("%.2f C", batch.temperatureC);
  } else {
    Serial.print("tidak valid");
  }
  Serial.printf(", Flow rate: %.3f L/min, Volume: %.3f L, Pulsa: %lu",
                batch.flowRateLPerMin, batch.flowVolumeIntervalL,
                static_cast<unsigned long>(batch.flowPulses));
  Serial.printf(", MPX5010DP ADC raw rata-rata: %.1f",
                batch.mpx5010dp.adcRaw);
  Serial.printf(", Tekanan raw/LUT/ESP: %.2f/%.2f/%.2f kPa",
                batch.mpx5010dp.raw.derivedValue,
                batch.mpx5010dp.lut.derivedValue,
                batch.mpx5010dp.analogReadMilliVolts.derivedValue);
  Serial.printf(", MQ-135 PPM raw/LUT/ESP: %.2f/%.2f/%.2f",
                batch.mq135.raw.derivedValue, batch.mq135.lut.derivedValue,
                batch.mq135.analogReadMilliVolts.derivedValue);
  Serial.printf(", MQ-4 PPM raw/LUT/ESP: %.2f/%.2f/%.2f\n",
                batch.mq4.raw.derivedValue, batch.mq4.lut.derivedValue,
                batch.mq4.analogReadMilliVolts.derivedValue);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  beginSensorReadings();
  if (!loadGasCalibration()) {
    Serial.println("[MQ] Pembacaan PPM dinonaktifkan sampai R0 tersedia.");
  }
  beginWiFi();
  beginMqtt();
}

void loop() {
  if (updateSensorReadings()) {
    const SensorSnapshot& readings = getSensorReadings();
    accumulateSensorReadings(readings);
    if (accumulator.batch.sampleCount >= kBatchSampleCount) {
      finishBatch();
    }
  }

  maintainWiFi();
  maintainMqtt();
  publishQueuedTelemetry();
}
