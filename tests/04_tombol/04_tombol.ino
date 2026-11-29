// Uji 04 - Push button tanpa debounce
// Tombol disambung ke GPIO 26 dan GND (kaki diagonal), memakai INPUT_PULLUP:
// ditekan = LOW, dilepas = HIGH.
// Sengaja tanpa debounce agar kontak longgar dan pantulan (bounce) terlihat.
// Tes yang dilakukan: didiamkan, ditahan, kabel digoyang, ditekan normal, diketuk cepat.

const int PIN_BTN = 26;
bool terakhir;
unsigned long tTerakhir = 0;
int jumlahTekan = 0, jumlahPerubahan = 0;

void setup() {
  Serial.begin(115200);
  delay(1500);
  pinMode(PIN_BTN, INPUT_PULLUP);
  terakhir = digitalRead(PIN_BTN);
  Serial.printf("Tes tombol siap. Kondisi awal: %s\n", terakhir == LOW ? "DITEKAN" : "lepas");
}

void loop() {
  bool sekarang = digitalRead(PIN_BTN);
  if (sekarang != terakhir) {
    unsigned long t = millis();
    jumlahPerubahan++;
    if (sekarang == LOW) jumlahTekan++;
    Serial.printf("[%lu ms] %s | selang: %lu ms | tekan=%d, perubahan=%d\n",
                  t, sekarang == LOW ? "DITEKAN" : "lepas", t - tTerakhir,
                  jumlahTekan, jumlahPerubahan);
    tTerakhir = t;
    terakhir = sekarang;
  }
}
