# Kalibrasi MQ

## Membaca nilai ADC mentah

1. Buka `adc_monitor\adc_monitor.ino` sebagai sketch Arduino IDE.
2. Unggah ke ESP32 dan buka Serial Monitor pada 115200 baud.
3. Nilai ADC mentah tekanan (GPIO 25), MQ-135 (GPIO 33), dan MQ-4
   (GPIO 32) ditampilkan setiap detik dalam rentang 0-4095, bersama tegangan
   hitung manual (`ADC / 4095 x 3,3 V`) dan tegangan dari
   `analogReadMilliVolts()` ESP (mV dan V). Hitungan manual adalah perkiraan;
   gunakan pembacaan mV ESP untuk hasil yang memperhitungkan kalibrasi ADC.

Sketch ini hanya membaca sensor analog. Sensor suhu DS18B20 menggunakan
antarmuka digital dan sensor flow menghasilkan pulsa, jadi keduanya tidak
memiliki nilai ADC untuk ditampilkan.

1. Pastikan sensor MQ-135 dan MQ-4 sudah dipanaskan/stabil dan berada di udara
   bersih sebelum menjalankan kalibrasi.
2. Dari folder proyek `arduino`, build dan unggah sketch dengan PlatformIO:

   ```powershell
   pio run -d calibration\mq_r0_calibration
   pio run -d calibration\mq_r0_calibration -t upload
   pio device monitor -d calibration\mq_r0_calibration -b 115200
   ```

3. Sketch berjalan satu kali saat board mulai. Serial menampilkan ADC raw dan
   tegangan raw, LUT, serta `analogReadMilliVolts()` untuk setiap sampel, lalu
   rata-rata tiga nilai R0 untuk masing-masing sensor MQ.
4. Sketch hanya menampilkan hasil; tidak menyimpan R0 ke NVS. Catat dan
   tentukan sendiri nilai R0 yang akan digunakan firmware utama. Reset board
   untuk menjalankan pengukuran lagi.

## Mengirim data MQTT dummy

1. Buka `mqtt_dummy\mqtt_dummy.ino` dan isi SSID/password Wi-Fi. Ubah alamat,
   port, dan kredensial MQTT bila diperlukan. Broker firmware utama memakai
   `mqtt.flespi.io:1883`; token Flespi digunakan sebagai username dengan
   password kosong.
2. Buka sketch dengan Arduino IDE. Pastikan library `PubSubClient` dan
   `ArduinoJson` sudah tersedia.
3. Pilih board ESP32 yang sama dan unggah sketch. Data contoh dengan nilai
   sensor dummy dikirim setiap 10 detik ke topik `sensor/data`; bentuk JSON-nya
   mengikuti payload firmware utama.

Untuk pengaturan Wi-Fi dan broker MQTT, salin `include\secrets.example.h`
menjadi `include\secrets.h`, lalu isi SSID/password, token Flespi, serta alamat
dan port broker secara lokal. `secrets.h` diabaikan oleh Git; jangan membagikan
atau meng-commit isinya.
