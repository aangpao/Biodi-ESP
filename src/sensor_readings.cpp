#include "sensor_readings.h"
#include "amang.h"

#include <DallasTemperature.h>
#include <FlowSensor.h>
#include <MQUnifiedsensor.h>
#include <OneWire.h>
#include <math.h>

namespace {
// Inisiasi Pin

// Suhu pin 22
// Flow pin 35
// Mq 4 pin 32
// Mq 135 pin 33
// Sensor mpx 25
constexpr uint8_t suhuPin = 22;
constexpr uint8_t flowPin = 35;
constexpr uint8_t tekananPin = 34;
constexpr uint8_t mq135Pin = 33;
constexpr uint8_t mq4Pin = 32;
// sensor -> 1.8 > 3.3 > ground
//               \-> esp32
constexpr float Rda = 1.8f; // nilai resistor pembagi tegangan dari sensor 
constexpr float Rdb = 3.3f; // nilai resistor pembagi tegangan dari sensor ke ground
// Inisiasi parameter sensor
constexpr float mq135RL = 1.0f;
constexpr float mq4RL = 2.0f;

constexpr float mq135R0 = 14.8086520f; // nilai R0 MQ-135 (diperoleh dari kalibrasi)
constexpr float mq4R0 = 2.110387f; // nilai R0 MQ-4 (diperoleh dari kalibrasi)
  /* MQ-135 Gas Sensor Regression Parameters
    Exponential regression:
  GAS      | a      | b
  CO       | 605.18 | -3.937  
  Alcohol  | 77.255 | -3.18 
  CO2      | 110.47 | -2.862
  Toluen  | 44.947 | -3.445
  NH4      | 102.2  | -2.473
  Aceton  | 34.668 | -3.369
  */
constexpr float mq135RegressionA = 110.47f;
constexpr float mq135RegressionB = -2.862f;
 /* MQ-4 Gas Sensor Regression Parameters
    Exponential regression:
  Gas    | a      | b
  LPG    | 3811.9 | -3.113
  CH4    | 1012.7 | -2.786
  CO     | 200000000000000 | -19.05
  Alcohol| 60000000000 | -14.01
  smoke  | 30000000 | -8.308
  */
constexpr float mq4RegressionA = 1012.7f;
constexpr float mq4RegressionB = -2.786f;
constexpr uint32_t intervalSensor = 1000; // interval pembacaan (1 detik)
// Inisiasi kelas sensor (selain pressure)
OneWire oneWire(suhuPin);
DallasTemperature suhuSensor(&oneWire);
FlowSensor flowSensor(YFS401, flowPin);
// MQUnifiedsensor MQ3(Board, Voltage_Resolution, ADC_Bit_Resolution, Pin, Type);
MQUnifiedsensor mq135Sensor("ESP-32", 3.3f, 12, mq135Pin, "MQ-135");
MQUnifiedsensor mq4Sensor("ESP-32", 3.3f, 12, mq4Pin, "MQ-4");
// Inisisasi variabel hasil sensor
SensorSnapshot readings;
bool initialized = false;
bool mqCalibrationReady = false;
uint32_t lastSampleAt = 0;
float previousFlowVolumeL = 0.0f;
uint32_t previousFlowReadAt = 0;

void IRAM_ATTR countFlowPulse() {
  flowSensor.count();
}
// Baca tegangan dari pin analog dan konversi ke volt
float readEspVoltage(uint8_t pin) {
  return static_cast<float>(analogReadMilliVolts(pin)) / 1000.0f;
}
float readRawVoltage(uint16_t rawReading) {
  return static_cast<float>(rawReading) * 3.3f / 4095.0f;
}
float readMpx5010PressureKpa(float bagiVoltage) {
  const float sensorVoltage = bagiVoltage * (Rda + Rdb) / Rdb;
  const float outputRatio = sensorVoltage / 5.0f;
  return (outputRatio - 0.04f) / 0.09f;
}
float readMqPpm(MQUnifiedsensor& sensor, float sensorVoltage) {
  if (!mqCalibrationReady || !isfinite(sensorVoltage) || sensorVoltage <= 0.0f) {
    return NAN;
  }

  sensor.externalADCUpdate(sensorVoltage);
  const float ppm = sensor.readSensor();
  return isfinite(ppm) && ppm >= 0.0f ? ppm : NAN;
}
void updateAnalogVoltages(AnalogSensorReading& reading, uint8_t pin) {
  const uint16_t rawReading = static_cast<uint16_t>(analogRead(pin));
  reading.adcRaw = static_cast<float>(rawReading);
  reading.raw.voltageV = readRawVoltage(rawReading);
  reading.lut.voltageV = readVoltageLutFromRaw(rawReading);
  reading.analogReadMilliVolts.voltageV = readEspVoltage(pin);
}

}  // namespace

void beginSensorReadings() {
// Inisiasiasi sensor analog
  analogReadResolution(12);
  analogSetPinAttenuation(tekananPin, ADC_11db);
  analogSetPinAttenuation(mq135Pin, ADC_11db);
  analogSetPinAttenuation(mq4Pin, ADC_11db);
// Inisiasi suhu
  suhuSensor.begin();
  suhuSensor.setResolution(12);
  suhuSensor.setWaitForConversion(false);
// Inisiasi flow sensor dan attach interrupt untuk menghitung pulsa
  flowSensor.begin(countFlowPulse);
  delay(1);
  flowSensor.read();
  previousFlowVolumeL = flowSensor.getVolume();
  previousFlowReadAt = millis();
// Inisiasi sensor gas MQ
  // mq135Sensor.setVCC(5.0f);
  mq135Sensor.setRL(mq135RL);
  mq135Sensor.setRegressionMethod(1);
  mq135Sensor.setA(mq135RegressionA);
  mq135Sensor.setB(mq135RegressionB);
  mq135Sensor.init();
// Inisiasi sensor gas MQ4
  // mq4Sensor.setVCC(5.0f);
  mq4Sensor.setRL(mq4RL);
  mq4Sensor.setRegressionMethod(1);
  mq4Sensor.setA(mq4RegressionA);
  mq4Sensor.setB(mq4RegressionB);
  mq4Sensor.init();

  const uint32_t now = millis();
  lastSampleAt = now;
  initialized = true;

  suhuSensor.requestTemperatures();
}
// R0 MQ diatur manual pada konstanta mq135R0 dan mq4R0 di atas.
bool loadGasCalibration() {
  if (!initialized) {
    return false;
  }

  mqCalibrationReady = isfinite(mq135R0) && mq135R0 > 0.0f &&
                       isfinite(mq4R0) && mq4R0 > 0.0f;
  if (mqCalibrationReady) {
    mq135Sensor.setR0(mq135R0);
    mq4Sensor.setR0(mq4R0);
  } else {
    Serial.println("[MQ] R0 belum tersedia. Jalankan sketch kalibrasi MQ.");
  }

  return mqCalibrationReady;
}

bool updateSensorReadings() {
  if (!initialized) {
    return false;
  }
// Baca sensor hanya jika interval sudah terpenuhi (1 detik)
  const uint32_t now = millis();
  if (now - lastSampleAt < intervalSensor) {
    return false;
  }
// Baca nilai suhu
  const float temperatureC = suhuSensor.getTempCByIndex(0);
  // Validasi suhu
  readings.temperatureValid = isfinite(temperatureC) && temperatureC != DEVICE_DISCONNECTED_C;
  readings.temperatureC = readings.temperatureValid ? temperatureC : NAN;
  suhuSensor.requestTemperatures();
// Baca nilai analog menggunakan ADC mentah, LUT, dan kalibrasi ESP
  updateAnalogVoltages(readings.mpx5010dp, tekananPin);
  readings.mpx5010dp.raw.derivedValue =
      readMpx5010PressureKpa(readings.mpx5010dp.raw.voltageV);
  readings.mpx5010dp.lut.derivedValue =
      readMpx5010PressureKpa(readings.mpx5010dp.lut.voltageV);
  readings.mpx5010dp.analogReadMilliVolts.derivedValue =
      readMpx5010PressureKpa(
          readings.mpx5010dp.analogReadMilliVolts.voltageV);

  updateAnalogVoltages(readings.mq135, mq135Pin);
  updateAnalogVoltages(readings.mq4, mq4Pin);
  readings.mq135.raw.derivedValue =
      readMqPpm(mq135Sensor, readings.mq135.raw.voltageV);
  readings.mq135.lut.derivedValue =
      readMqPpm(mq135Sensor, readings.mq135.lut.voltageV);
  readings.mq135.analogReadMilliVolts.derivedValue =
      readMqPpm(mq135Sensor, readings.mq135.analogReadMilliVolts.voltageV);
  readings.mq4.raw.derivedValue =
      readMqPpm(mq4Sensor, readings.mq4.raw.voltageV);
  readings.mq4.lut.derivedValue =
      readMqPpm(mq4Sensor, readings.mq4.lut.voltageV);
  readings.mq4.analogReadMilliVolts.derivedValue =
      readMqPpm(mq4Sensor, readings.mq4.analogReadMilliVolts.voltageV);

// Baca nilai flow dan volume
  flowSensor.read();
  const float totalVolumeL = flowSensor.getVolume();
  const uint32_t flowReadAt = millis();
  const uint32_t flowElapsedMs = flowReadAt - previousFlowReadAt;
  const bool totalVolumeValid = isfinite(totalVolumeL) && totalVolumeL >= 0.0f;
  const float currentFlowVolumeL =
      totalVolumeValid ? totalVolumeL : previousFlowVolumeL;
  readings.flowVolumeIntervalL = currentFlowVolumeL - previousFlowVolumeL;
  if (!isfinite(readings.flowVolumeIntervalL) ||
      readings.flowVolumeIntervalL < 0.0f) {
    readings.flowVolumeIntervalL = 0.0f;
  }
  readings.flowVolumeTotalL = currentFlowVolumeL;
  if (!totalVolumeValid) {
    Serial.println(
        "[FLOW] Volume library tidak valid; memakai nilai total terakhir.");
  }
  // FlowSensor uses whole elapsed seconds, which can become zero below 1000 ms.
  const float flowRateLPerMin =
      flowElapsedMs > 0
          ? readings.flowVolumeIntervalL * 60000.0f / flowElapsedMs
          : 0.0f;
  readings.flowRateLPerMin =
      isfinite(flowRateLPerMin) ? flowRateLPerMin : 0.0f;
  readings.flowPulsesTotal = flowSensor.getPulse();
  previousFlowVolumeL = currentFlowVolumeL;
  previousFlowReadAt = flowReadAt;
// selesai
  lastSampleAt = now;
  return true;
}

const SensorSnapshot& getSensorReadings() {
  return readings;
}
