// Uji 06 - Buzzer
// Buzzer (+) ke GPIO 19, (-) ke GND.
// Berbunyi 1 detik lalu diam 1 detik, berulang. Sinyal dibuat dengan tone() 2,5 kHz,
// sama seperti kode final. Setelah itu, dua pola dari kode final diputar bergantian:
// pola peringatan (100 ms tiap 1,2 detik) dan pola trip (200 ms tiap 250 ms).

const int BUZZER_PIN = 19;
const int FREKUENSI = 2500;

void bunyi(unsigned long nyala, unsigned long periode, unsigned long durasiTotal) {
  unsigned long mulai = millis();
  while (millis() - mulai < durasiTotal) {
    tone(BUZZER_PIN, FREKUENSI);
    delay(nyala);
    noTone(BUZZER_PIN);
    delay(periode - nyala);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(BUZZER_PIN, OUTPUT);
  Serial.println("Tes buzzer siap.");
}

void loop() {
  Serial.println("Bunyi 1 detik / diam 1 detik (3x)");
  for (int i = 0; i < 3; i++) {
    tone(BUZZER_PIN, FREKUENSI);
    delay(1000);
    noTone(BUZZER_PIN);
    delay(1000);
  }

  Serial.println("Pola PERINGATAN: 100 ms tiap 1,2 detik");
  bunyi(100, 1200, 6000);

  Serial.println("Pola TRIP: 200 ms tiap 250 ms");
  bunyi(200, 250, 3000);

  delay(2000);
}
