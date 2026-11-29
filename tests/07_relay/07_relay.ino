// Uji 07 - Modul relay 1 kanal (aktif-LOW)
// Relay VCC -> V, GND -> G, IN -> GPIO 13.
// Relay dinyalakan 2 detik lalu dimatikan 2 detik, berulang.
// Pada modul aktif-LOW: IN = LOW -> relay ON (klik, LED modul menyala),
// IN = HIGH -> relay OFF.
// Pin diset HIGH sebelum dijadikan OUTPUT agar relay tidak sempat ON saat ESP32 baru menyala.

const int RELAY_PIN = 13;
const bool RELAY_ACTIVE_LOW = true;

void setRelay(bool on) {
  digitalWrite(RELAY_PIN, (on ^ RELAY_ACTIVE_LOW) ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? HIGH : LOW);  // OFF lebih dulu
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);
  Serial.println("Tes relay siap.");
}

void loop() {
  setRelay(true);
  Serial.println("Relay ON");
  delay(2000);
  setRelay(false);
  Serial.println("Relay OFF");
  delay(2000);
}
