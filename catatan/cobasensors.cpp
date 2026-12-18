// #TODO buat class pressure tersendiri untuk sesuai teori



#include <Arduino.h>
// sensor
#include <DallasTemperature.h> 
#include <OneWire.h>
#include <FlowSensor.h>
#include <Pressure.h>
#include <MQUnifiedsensor.h>

// Sensor pin definisi
constexpr uint8_t suhuPin     = 4;
constexpr uint8_t flowPin     = 25;
constexpr uint8_t pressurePin = 34;
constexpr uint8_t mq135Pin    = 35;
constexpr uint8_t mq4Pin      = 32;

//DEFINISI MASING MASING INPUT CLASS SENSOR
#define typeFlow YFS201
#define typePressure MPX5010

// Untuk MQ2 dan MQ4, sesuaikan dengan sensor yang digunakan
#define Board ("ESP-32")
#define Voltage_Resolution (3.3) // ini juga cek,
#define ADC_Bit_Resolution (12) // spesial buat ESP32 nih, nanti cek ulang 
#define ratioMQ135CleanAir (3.6) // nanti cari tau ini 
//RS / R0 = 3.6 ppm  
//#define calibration_button 13 //Pin to calibrate your sensor

#define RatioMQ4CleanAir   (4.4) //RS / R0 = 60 ppm  // ini jugaaaa nanti cari tau nilainya
#define typeMQ135 ("MQ-135")
#define typeMQ4 ("MQ-4")
// constexpr uint32_t sampleIntervalMs = 1000;
// constexpr uint32_t temperatureConversionMs = 375;
// constexpr float flowPulsesPerLiter = 450.0f;
// constexpr float flowPulsesPerLiterPerMinute = 7.5f;

// Pembentukan kelas
OneWire oneWire(suhuPin);
DallasTemperature suhuSensor(&oneWire);
FlowSensor flowSensor(typeFlow, flowPin);
Pressure pressureSensor(pressurePin); // (pressurePin, (INI NANTI DIUKUR DENGAN MULTIMETER, MASUKKAN NILAI VOLTASE SENSOR))
MQUnifiedsensor mq135Sensor(Board, Voltage_Resolution, ADC_Bit_Resolution, mq135Pin, typeMQ135);
MQUnifiedsensor mq4Sensor(Board, Voltage_Resolution, ADC_Bit_Resolution, mq4Pin, typeMQ4);


// volatile uint32_t flowPulsesInWindow = 0;
// SensorReadings readings = {};
// uint64_t totalFlowPulses = 0;
// uint32_t lastSampleAt = 0;
// uint32_t lastTemperatureRequestAt = 0;
// bool temperatureConversionPending = false;

void IRAM_ATTR count() {
  flowSensor.count();
}


akuu hebat

void setup() {
  Serial.begin(115200); // nanti di cek

  suhuSensor.begin();
  suhuSensor.setResolution(12);

  flowSensor.begin(count);
  pressureSensor.Init();
  mq135Sensor.init();
  mq4Sensor.init();
}

// loop() {
  // Implementasi pembacaan sensor dan logika lainnya
  // Contoh:

void updateSensors(){
  suhuSensor.requestTemperatures();
  float suhu = suhuSensor.getTempCByIndex(0);
  // Validasi
  momonyo.suhuValid = isfinite(suhu) && suhu != DEVICE_DISCONNECTED_C;
  momonyo.suhu = momonyo.suhuValid ? suhu : NAN;
  // Serial.print("Suhu: ");
  // Serial.println(suhu);

  flowSensor.read();
  float flowRate = flowSensor.getFlowRate_m();
  // Serial.print("Flow Rate: ");
  // Serial.println(flowRate);

  float tekanan = pressureSensor.Get(MPX5010, KPA);
  // Serial.print("Tekanan: ");
  // Serial.println(tekanan);

  mq135Sensor.update();
  float mq135Ppm = mq135Sensor.readSensor();
  // Serial.print("MQ135 PPM: ");
  // Serial.println(mq135Ppm);

  mq4Sensor.update();
  float mq4Ppm = mq4Sensor.readSensor();
  // Serial.print("MQ4 PPM: ");
  // Serial.println(mq4Ppm);

  delay(1000); // Delay untuk pembacaan berikutnya
}






// LIBRARY OneWire + DallasTemperature
// //DS18B20 DIGITAL
// void readSuhu() {
//   // Implementasi pembacaan suhu dari sensor
//   // Contoh: float suhu = sensorSuhu.read();
//   // Serial.print("Suhu: ");
//   // Serial.println(suhu);
// }


// LIBRARY FlowSensor
// //YF-S401 FLOW DIGITAL PULSE
// void readFlow() {
//   // Implementasi pembacaan flow dari sensor
//   // Contoh: float flow = sensorFlow.read();
//     // Serial.print("Flow: ");
//     // Serial.println(flow);
// }


// LIBRARY NXPPressureSensors
// //MPX5010 ANALOG
// void readTekanan() {
//   // Implementasi pembacaan tekanan dari sensor
//   // Contoh: float tekanan = sensorTekanan.read();
//     // Serial.print("Tekanan: ");
//     // Serial.println(tekanan);
// }
    
// LIBRARY MQUnifiedsensor
// MQ135 untuk gas CO2 (karbon dioksida)
// //MQ135 ANALOG BISA DIGITAL JUGA BISA 
// void readMQ135() {
//   // Implementasi pembacaan MQ135 dari sensor
//   // Contoh: float mq135 = sensorMQ135.read();
//     // Serial.print("MQ135: ");
//     // Serial.println(mq135);
// }

// LIBRARY MQUnifiedsensor
// MQ 4 untuk gas CH4 (metana)
// //MQ4 ANALOG BISA DIGITAL JUGA BISA
// void readMQ4() {
//   // Implementasi pembacaan MQ4 dari sensor
//   // Contoh: float mq4 = sensorMQ4.read();
//     // Serial.print("MQ4: ");
//     // Serial.println(mq4);
// }

// void readWaktu() {
//   // Implementasi pembacaan waktu dari RTC
//   // Contoh: String waktu = rtc.getTime();
//     // Serial.print("Waktu: ");
//     // Serial.println(waktu);
// }