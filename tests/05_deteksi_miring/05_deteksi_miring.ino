// Uji 05 - Deteksi miring awal dengan MPU6050
// Menghitung sudut kemiringan sensor dari posisi datar. Bila sudut melewati
// TILT_DEG selama TILT_HOLD_MS, sistem "terkunci" dan LED menyala.
// Untuk membuka kunci: luruskan sensor, lalu kirim huruf apa saja lewat Serial Monitor.
// Temuan uji ini: geseran cepat juga bisa memicu kunci (kemiringan semu 48-55 derajat),
// sehingga kode final memakai syarat durasi 600 ms dan jeda 1 detik setelah setrika diangkat.

#include <Wire.h>
#include <math.h>

const int SDA_PIN = 21;
const int SCL_PIN = 22;
const int LED_PIN = 2;              // LED bawaan ESP32 DevKit
const uint8_t MPU_ADDR = 0x68;
const float TILT_DEG = 45.0;        // batas sudut
const unsigned long TILT_HOLD_MS = 200;
const int MAKS_GAGAL = 3;           // gagal baca berturut-turut sebelum dikunci

bool terkunci = false;
unsigned long mulaiMiring = 0;
unsigned long terakhirCetak = 0;
int gagalBeruntun = 0;
float sudut = 0;

bool bacaAkselerasi(float &ax, float &ay, float &az) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, (uint8_t)6) != 6) return false;
  int16_t x = (Wire.read() << 8) | Wire.read();
  int16_t y = (Wire.read() << 8) | Wire.read();
  int16_t z = (Wire.read() << 8) | Wire.read();
  ax = x / 16384.0; ay = y / 16384.0; az = z / 16384.0;
  return true;
}

void kunci(const char* alasan) {
  terkunci = true;
  digitalWrite(LED_PIN, HIGH);
  Serial.printf(">>> TERKUNCI: %s. Luruskan, lalu kirim huruf apa saja untuk membuka.\n", alasan);
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0x00);   // bangunkan sensor
  Wire.endTransmission();
  Serial.println("Tes deteksi miring siap.");
}

void loop() {
  float ax, ay, az;
  if (bacaAkselerasi(ax, ay, az)) {
    gagalBeruntun = 0;
    float mag = sqrt(ax * ax + ay * ay + az * az);
    if (mag > 0.01) sudut = acos(constrain(az / mag, -1.0, 1.0)) * 180.0 / PI;

    if (!terkunci) {
      if (sudut > TILT_DEG) {
        if (mulaiMiring == 0) mulaiMiring = millis();
        if (millis() - mulaiMiring >= TILT_HOLD_MS) kunci("miring terkonfirmasi");
      } else {
        mulaiMiring = 0;
      }
    }
  } else {
    gagalBeruntun++;
    if (!terkunci && gagalBeruntun >= MAKS_GAGAL) kunci("sensor gagal dibaca");
  }

  if (Serial.available()) {
    while (Serial.available()) Serial.read();
    if (terkunci && gagalBeruntun == 0 && sudut < TILT_DEG / 2) {
      terkunci = false; mulaiMiring = 0; digitalWrite(LED_PIN, LOW);
      Serial.println("Kunci dibuka.");
    } else {
      Serial.println("Belum aman, kunci tetap.");
    }
  }

  if (millis() - terakhirCetak >= 200) {
    terakhirCetak = millis();
    Serial.printf("Sudut: %5.1f deg | %s\n", sudut, terkunci ? "TERKUNCI" : "aman");
  }
  delay(10);
}
