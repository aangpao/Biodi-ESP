#ifndef ANALOG_MEASUREMENTS_H
#define ANALOG_MEASUREMENTS_H

#include <math.h>

struct AnalogMethodReading {
  float voltageV = NAN;
  float derivedValue = NAN;
};

struct AnalogSensorReading {
  float adcRaw = NAN;
  AnalogMethodReading raw;
  AnalogMethodReading lut;
  AnalogMethodReading analogReadMilliVolts;
};

#endif
