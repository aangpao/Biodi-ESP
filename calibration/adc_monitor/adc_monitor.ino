#include <Arduino.h>

namespace {

constexpr uint8_t kPressurePin = 25;
constexpr uint8_t kMq135Pin = 33;
constexpr uint8_t kMq4Pin = 32;
constexpr uint32_t kPrintIntervalMs = 1000;
constexpr float kManualAdcFullScaleVolts = 3.3f;
constexpr uint16_t kAdcMaxValue = 4095;

uint32_t lastPrintAt = 0;

void printSensorAdc(const char* name, uint8_t pin) {
  const uint16_t adcValue = static_cast<uint16_t>(analogRead(pin));
  const float manualVoltage =
      static_cast<float>(adcValue) * kManualAdcFullScaleVolts / kAdcMaxValue;
  const uint32_t espMillivolts = analogReadMilliVolts(pin);
  const float espVoltage = static_cast<float>(espMillivolts) / 1000.0f;

  Serial.printf(
      "%s (GPIO %u) | ADC 12-bit: %u | Hitung manual: %.3f V | "
      "ESP: %lu mV (%.3f V)\n",
      name, static_cast<unsigned>(pin), static_cast<unsigned>(adcValue),
      manualVoltage, static_cast<unsigned long>(espMillivolts), espVoltage);
}

void printAdcValues() {
  printSensorAdc("Tekanan", kPressurePin);
  printSensorAdc("MQ-135", kMq135Pin);
  printSensorAdc("MQ-4", kMq4Pin);
  Serial.println();
}

}  // namespace

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(kPressurePin, ADC_11db);
  analogSetPinAttenuation(kMq135Pin, ADC_11db);
  analogSetPinAttenuation(kMq4Pin, ADC_11db);

  Serial.println("ADC mentah 12-bit dan tegangan sensor analog");
  Serial.println("Tegangan manual memakai asumsi rentang ADC 0-3.3 V.");
}

void loop() {
  const uint32_t now = millis();
  if (now - lastPrintAt >= kPrintIntervalMs) {
    lastPrintAt = now;
    printAdcValues();
  }
}
