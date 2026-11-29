// Uji 03 - Pembacaan MPU6050 (GY-521) lewat register
// Wiring: VCC -> 3V3, GND -> GND, SDA -> GPIO 21, SCL -> GPIO 22, AD0 -> GND.
// Output tiap 200 ms: percepatan (g), roll & pitch (derajat), giroskop (deg/s), suhu chip (C).
// Pada posisi datar dan diam, sumbu z seharusnya terbaca sekitar 1 g.

#include <Wire.h>
#include <math.h>

const int SDA_PIN = 21;
const int SCL_PIN = 22;
uint8_t addr = 0x68;

bool tulisReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

int bacaReg(uint8_t reg) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(addr, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

bool cariSensor() {
  const uint8_t kandidat[2] = {0x68, 0x69};
  for (int i = 0; i < 2; i++) {
    Wire.beginTransmission(kandidat[i]);
    if (Wire.endTransmission() == 0) {
      addr = kandidat[i];
      return true;
    }
  }
  return false;
}

void selfTest() {
  int who = bacaReg(0x75);  // WHO_AM_I
  Serial.printf("WHO_AM_I = 0x%02X %s\n", who,
                (who == 0x68 || who == 0x70 || who == 0x72) ? "(OK)" : "(tidak dikenal, cek modul)");
  Serial.println("Acc(g): x y z | Roll Pitch | Gyro(dps): x y z | Suhu chip");
}

bool bacaData(int16_t raw[7]) {
  Wire.beginTransmission(addr);
  Wire.write(0x3B);  // ACCEL_XOUT_H
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, (uint8_t)14) != 14) return false;
  for (int i = 0; i < 7; i++) {
    raw[i] = (int16_t)((Wire.read() << 8) | Wire.read());
  }
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("=== TES MPU6050 ===");
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000);

  while (!cariSensor()) {
    Serial.println("MPU6050 TIDAK TERDETEKSI di 0x68 maupun 0x69. Cek daya, SDA, SCL, solderan. Coba lagi...");
    delay(2000);
  }
  Serial.printf("Sensor ditemukan di alamat 0x%02X", addr);
  Serial.println(addr == 0x68 ? " (AD0 ke GND, benar)" : " (AD0 terbaca HIGH, cek sambungan AD0)");

  tulisReg(0x6B, 0x00);   // bangunkan sensor
  delay(100);
  selfTest();
}

void loop() {
  int16_t raw[7];
  if (!bacaData(raw)) {
    Serial.println("Gagal membaca data MPU6050");
    delay(500);
    return;
  }

  // Rentang bawaan: akselerometer +-2 g (16384 LSB/g), giroskop +-250 dps (131 LSB/dps)
  float ax = raw[0] / 16384.0, ay = raw[1] / 16384.0, az = raw[2] / 16384.0;
  float suhu = raw[3] / 340.0 + 36.53;
  float gx = raw[4] / 131.0, gy = raw[5] / 131.0, gz = raw[6] / 131.0;

  float roll  = atan2(ay, az) * 180.0 / PI;
  float pitch = atan2(-ax, sqrt(ay * ay + az * az)) * 180.0 / PI;

  Serial.printf("Acc(g): %6.2f %6.2f %6.2f | Roll: %6.1f Pitch: %6.1f | Gyro(dps): %6.1f %6.1f %6.1f | %4.1f C\n",
                ax, ay, az, roll, pitch, gx, gy, gz, suhu);
  delay(200);
}
