// Uji 01 - Cek level pin I2C (SDA = GPIO 21, SCL = GPIO 22)
// Dipakai saat I2C scanner tidak menemukan sensor: membaca level SDA/SCL
// tanpa pull-up internal. Pada modul GY-521 yang tersambung benar, kedua
// pin seharusnya terbaca 1 karena modul punya resistor pull-up sendiri.

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(21, INPUT);   // tanpa pull-up
  pinMode(22, INPUT);
}

void loop() {
  Serial.printf("SDA=%d SCL=%d\n", digitalRead(21), digitalRead(22));
  delay(500);
}
