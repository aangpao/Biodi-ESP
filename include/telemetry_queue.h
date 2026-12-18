#ifndef TELEMETRY_QUEUE_H
#define TELEMETRY_QUEUE_H

#include <Arduino.h>
#include <math.h>

#include "analog_measurements.h"

struct TelemetryBatch {
  uint32_t uptimeStartMs = 0;
  uint32_t uptimeEndMs = 0;
  double sensorStartEpoch = 0.0;
  double sensorEndEpoch = 0.0;
  double recordedAtEpoch = 0.0;
  uint32_t sampleCount = 0;
  float temperatureC = NAN;
  float flowRateLPerMin = 0.0f;
  float flowVolumeIntervalL = 0.0f;
  float flowVolumeTotalL = 0.0f;
  uint32_t flowPulses = 0;
  AnalogSensorReading mpx5010dp;
  AnalogSensorReading mq135;
  AnalogSensorReading mq4;
  bool temperatureValid = false;
};

constexpr size_t kTelemetryQueueCapacity = 480;

bool enqueueTelemetryBatch(const TelemetryBatch& batch);
bool peekTelemetryBatch(TelemetryBatch& batch);
void removeTelemetryBatch();
uint32_t getTelemetryQueueSize();
uint32_t getTelemetryDroppedCount();

#endif
