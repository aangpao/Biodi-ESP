#include <MQUnifiedsensor.h>
#include <math.h>

#include "../../src/amang.cpp"

namespace {

constexpr uint8_t kCalibrationSamples = 20;
constexpr uint16_t kCalibrationSampleIntervalMs = 200;
constexpr uint8_t kAdcResolutionBits = 12;
constexpr float kAdcVoltageResolution = 3.3f;
constexpr float kMqSensorSupplyVoltage = 5.0f;
constexpr float kMq135LoadResistanceKOhm = 1.0f;
constexpr float kMq4LoadResistanceKOhm = 2.0f;
constexpr float kMq135CleanAirRatio = 3.6f;
constexpr float kMq4CleanAirRatio = 4.4f;
constexpr uint8_t kMq135Pin = 33;
constexpr uint8_t kMq4Pin = 32;

MQUnifiedsensor mq135Sensor("ESP-32", kAdcVoltageResolution,
                            kAdcResolutionBits, kMq135Pin, "MQ-135");
MQUnifiedsensor mq4Sensor("ESP-32", kAdcVoltageResolution,
                          kAdcResolutionBits, kMq4Pin, "MQ-4");

struct AnalogSample {
  float adcRaw = NAN;
  float rawVoltageV = NAN;
  float lutVoltageV = NAN;
  float espVoltageV = NAN;
};

struct R0Accumulator {
  double total = 0.0;
  uint8_t count = 0;
};

struct SensorR0Results {
  R0Accumulator raw;
  R0Accumulator lut;
  R0Accumulator esp;
};

float readRawVoltage(uint16_t rawReading) {
  return static_cast<float>(rawReading) * kAdcVoltageResolution / 4095.0f;
}

AnalogSample readAnalogSample(uint8_t pin) {
  AnalogSample sample;
  const int rawReading = analogRead(pin);
  if (rawReading >= 0 && rawReading < 4096) {
    const uint16_t rawAdc = static_cast<uint16_t>(rawReading);
    sample.adcRaw = static_cast<float>(rawAdc);
    sample.rawVoltageV = readRawVoltage(rawAdc);
    sample.lutVoltageV = readVoltageLutFromRaw(rawAdc);
  }
  sample.espVoltageV =
      static_cast<float>(analogReadMilliVolts(pin)) / 1000.0f;
  return sample;
}

void accumulateR0(MQUnifiedsensor& sensor, float voltageV,
                  float cleanAirRatio, R0Accumulator& result) {
  if (!isfinite(voltageV) || voltageV <= 0.0f ||
      voltageV >= kMqSensorSupplyVoltage) {
    return;
  }

  sensor.externalADCUpdate(voltageV);
  const float r0 = sensor.calibrate(cleanAirRatio);
  if (isfinite(r0) && r0 > 0.0f) {
    result.total += r0;
    ++result.count;
  }
}

float averageR0(const R0Accumulator& result) {
  return result.count > 0
             ? static_cast<float>(result.total / result.count)
             : NAN;
}

void printR0(const char* label, const R0Accumulator& result) {
  const float average = averageR0(result);
  if (isfinite(average)) {
    Serial.printf("  %-24s %.6f kOhm (%u/%u sampel)\n", label, average,
                  static_cast<unsigned>(result.count),
                  static_cast<unsigned>(kCalibrationSamples));
  } else {
    Serial.printf("  %-24s tidak valid (0/%u sampel)\n", label,
                  static_cast<unsigned>(kCalibrationSamples));
  }
}

void printSensorR0(const char* sensorName, const SensorR0Results& results) {
  Serial.printf("\n%s R0 rata-rata:\n", sensorName);
  printR0("raw", results.raw);
  printR0("LUT", results.lut);
  printR0("analogReadMilliVolts", results.esp);
}

void printAnalogSample(uint8_t sampleNumber, const char* sensorName,
                       const AnalogSample& sample) {
  Serial.printf(
      "Sampel %u/%u | %s ADC raw=%.0f, V raw=%.4f V, V LUT=%.4f V, "
      "V analogReadMilliVolts=%.4f V\n",
      static_cast<unsigned>(sampleNumber),
      static_cast<unsigned>(kCalibrationSamples), sensorName, sample.adcRaw,
      sample.rawVoltageV, sample.lutVoltageV, sample.espVoltageV);
}

void calibrateOnce() {
  SensorR0Results mq135Results;
  SensorR0Results mq4Results;

  Serial.println("Kalibrasi dimulai. Pastikan sensor stabil di udara bersih.");
  for (uint8_t sample = 0; sample < kCalibrationSamples; ++sample) {
    const AnalogSample mq135 = readAnalogSample(kMq135Pin);
    const AnalogSample mq4 = readAnalogSample(kMq4Pin);

    printAnalogSample(sample + 1, "MQ-135", mq135);
    printAnalogSample(sample + 1, "MQ-4", mq4);

    accumulateR0(mq135Sensor, mq135.rawVoltageV, kMq135CleanAirRatio,
                 mq135Results.raw);
    accumulateR0(mq135Sensor, mq135.lutVoltageV, kMq135CleanAirRatio,
                 mq135Results.lut);
    accumulateR0(mq135Sensor, mq135.espVoltageV, kMq135CleanAirRatio,
                 mq135Results.esp);

    accumulateR0(mq4Sensor, mq4.rawVoltageV, kMq4CleanAirRatio,
                 mq4Results.raw);
    accumulateR0(mq4Sensor, mq4.lutVoltageV, kMq4CleanAirRatio,
                 mq4Results.lut);
    accumulateR0(mq4Sensor, mq4.espVoltageV, kMq4CleanAirRatio,
                 mq4Results.esp);

    delay(kCalibrationSampleIntervalMs);
  }

  printSensorR0("MQ-135", mq135Results);
  printSensorR0("MQ-4", mq4Results);
  Serial.println("\nHasil hanya ditampilkan di Serial; tidak disimpan ke NVS.");
  Serial.println("Kalibrasi selesai. Reset board untuk menjalankan ulang.");
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(2000);

  analogReadResolution(kAdcResolutionBits);
  analogSetPinAttenuation(kMq135Pin, ADC_11db);
  analogSetPinAttenuation(kMq4Pin, ADC_11db);

  // mq135Sensor.setVCC(kMqSensorSupplyVoltage);
  mq135Sensor.setRL(kMq135LoadResistanceKOhm);
  mq135Sensor.init();
  // mq4Sensor.setVCC(kMqSensorSupplyVoltage);
  mq4Sensor.setRL(kMq4LoadResistanceKOhm);
  mq4Sensor.init();

  calibrateOnce();
}

void loop() {
  delay(1000);
}
