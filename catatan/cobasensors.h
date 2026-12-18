#ifndef COBASENSORS_H
#define COBASENSORS_H

#include <Arduino.h>

struct SensorReadings {
  float temperatureC;
  float flowRateLPerMin;
  float totalVolumeL;
  uint32_t flowPulses;
  uint16_t pressureAdc;
  uint16_t mq2Adc;
  uint16_t mq4Adc;
  bool temperatureValid;
};

void beginSensors();
bool updateSensors();
const SensorReadings& getSensorReadings();

#endif