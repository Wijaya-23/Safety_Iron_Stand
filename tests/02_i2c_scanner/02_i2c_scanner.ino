// Uji 02 - I2C scanner
// Mencari semua perangkat I2C di jalur SDA = GPIO 21, SCL = GPIO 22.
// Hasil yang diharapkan untuk MPU6050 dengan AD0 ke GND: "Ditemukan perangkat di 0x68".

#include <Wire.h>

void setup() {
  Serial.begin(115200);
  delay(1500);
  Wire.begin(21, 22);
  Serial.println("I2C scanner siap");
}

void loop() {
  int jumlah = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("Ditemukan perangkat di 0x%02X\n", addr);
      jumlah++;
    }
  }
  if (jumlah == 0) Serial.println("Tidak ada perangkat I2C");
  Serial.println("---");
  delay(3000);
}
