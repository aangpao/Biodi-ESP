#ifndef SENSOR_READINGS_H
#define SENSOR_READINGS_H

#include <Arduino.h>
#include <math.h>

#include "analog_measurements.h"

struct SensorSnapshot {
  float temperatureC = NAN;
  float flowRateLPerMin = 0.0f;
  float flowVolumeIntervalL = 0.0f;
  float flowVolumeTotalL = 0.0f;
  uint32_t flowPulsesTotal = 0;
  AnalogSensorReading mpx5010dp;
  AnalogSensorReading mq4;
  AnalogSensorReading mq135;
  bool temperatureValid = false;
};

void beginSensorReadings();
bool loadGasCalibration();
bool updateSensorReadings();
const SensorSnapshot& getSensorReadings();

#endif
