#include <Wire.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <WiFi.h>
#include <PubSubClient.h>

// ==============================================
// SMART IRON SAFETY STAND
// ESP32 WROOM-32
// AUTO ACTIVATION VERSION
// ==============================================


// 1. PIN CONFIGURATION

#define BTN_PRESENCE 26
#define BTN_STOP      4
#define BTN_CONFIRM  16

#define RELAY_PIN    13
#define BUZZER_PIN   19

#define SDA_PIN      21
#define SCL_PIN      22

#define MPU_ADDR     0x68


// 2. HARDWARE SETTINGS

// Default asumsi relay aktif LOW.
// Ubah menjadi false jika hasil pengujian
// menunjukkan relay aktif HIGH.

#define RELAY_ACTIVE_LOW true
#define BUZZER_ENABLED true  // Satu passive buzzer pada GPIO 19.

// Passive buzzer memerlukan sinyal frekuensi (tone), bukan HIGH tetap.
// Pastikan buzzer/rangkaian driver sesuai dengan level 3.3V ESP32.
// Jika buzzer membutuhkan arus lebih besar, gunakan transistor/driver.

// Kredensial WiFi dan MQTT (ssid, password, mqtt_server, mqtt_port,
// mqtt_user, mqtt_password) disimpan di secrets.h dan TIDAK diunggah ke
// repositori. Salin secrets.example.h menjadi secrets.h, lalu isi nilainya.
#include "secrets.h"

const char* DEVICE_ID = "IRON-001";
const char* TOPIC_TELEMETRY = "smartiron/IRON-001/telemetry";
const char* TOPIC_STATUS = "smartiron/IRON-001/status";
const char* TOPIC_COMMAND = "smartiron/IRON-001/command";
const char* TOPIC_EVENT = "smartiron/IRON-001/event";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

unsigned long lastWifiRetry = 0;
unsigned long lastMqttAttempt = 0;
unsigned long lastTelemetryPublish = 0;
unsigned long lastStatusPublish = 0;

bool remoteStopRequested = false;

// 3. TIMER SETTINGS

const unsigned long WARNING_TIME = 15000;
const unsigned long TRIP_TIME = 25000;

const unsigned long SENSOR_INTERVAL = 20;

const unsigned long DEBOUNCE_TIME = 35;

const unsigned long CALIBRATION_WAIT = 700;

const float GYRO_THRESHOLD = 10.0;
const float ACCEL_THRESHOLD = 0.15;

const float TILT_LIMIT = 65.0;

const unsigned long TILT_HOLD_TIME = 600;

// PASSIVE BUZZER SETTINGS
// Pola 15 detik: bunyi singkat dan jarang sebagai peringatan awal.
// Pola 25 detik: bunyi jauh lebih rapat sebagai alarm safety trip.
// Frekuensi mengatur nada, bukan volume akustik sebenarnya.
const unsigned int BUZZER_FREQUENCY = 2500;
const unsigned long WARNING_BEEP_PERIOD = 1200;
const unsigned long WARNING_BEEP_ON = 100;
const unsigned long TRIP_BEEP_PERIOD = 250;
const unsigned long TRIP_BEEP_ON = 200;


// 4. SYSTEM VARIABLES

bool systemArmed = false;
bool systemTripped = false;
bool warningActive = false;

bool imuOK = false;
bool baselineValid = false;

bool lastParked = true;
bool stopLatched = false;

bool relayKnown = false;
bool relayCommanded = false;

bool buzzerState = false;

bool calibrationPending = true;

unsigned long lastActivity = 0;
unsigned long lastSensorRead = 0;

unsigned long lastTimerLog = 0;
unsigned long lastSensorLog = 0;

unsigned long parkedSince = 0;
unsigned long liftedAt = 0;
unsigned long tiltSince = 0;

int sensorErrors = 0;
int shockCount = 0;

float baselineRoll = 0;
float baselinePitch = 0;


// ==============================================
// 5. BUTTON STRUCTURE
// ==============================================

struct Button {

  byte pin;

  bool stableState;
  bool lastReading;

  bool pressEvent;

  unsigned long lastChange;
};


Button btnPresence = {
  BTN_PRESENCE, HIGH, HIGH, false, 0
};

Button btnStop = {
  BTN_STOP, HIGH, HIGH, false, 0
};

Button btnConfirm = {
  BTN_CONFIRM, HIGH, HIGH, false, 0
};


// ==============================================
// 6. BUTTON FUNCTIONS
// ==============================================

void initButton(Button &b) {

  pinMode(b.pin, INPUT_PULLUP);

  b.stableState = digitalRead(b.pin);
  b.lastReading = b.stableState;

  b.lastChange = millis();
}


void updateButton(Button &b) {

  bool reading = digitalRead(b.pin);

  if (reading != b.lastReading) {

    b.lastReading = reading;
    b.lastChange = millis();
  }

  if (millis() - b.lastChange >= DEBOUNCE_TIME) {

    if (reading != b.stableState) {

      b.stableState = reading;

      if (reading == LOW) {
        b.pressEvent = true;
      }
    }
  }
}


bool takePress(Button &b) {

  if (b.pressEvent) {

    b.pressEvent = false;

    return true;
  }

  return false;
}


bool isPressed(Button &b) {

  return b.stableState == LOW;
}


// ==============================================
// 7. RELAY CONTROL
// ==============================================

void setRelay(bool on) {

  bool outputLevel;

  if (RELAY_ACTIVE_LOW) {
    outputLevel = !on;
  } else {
    outputLevel = on;
  }

  digitalWrite(
    RELAY_PIN,
    outputLevel ? HIGH : LOW
  );

  if (!relayKnown || relayCommanded != on) {

    relayKnown = true;
    relayCommanded = on;

    if (on) {
      Serial.println(">>> RELAY ON");
    } else {
      Serial.println(">>> RELAY OFF");
    }
  }
}


// ==============================================
// 8. BUZZER CONTROL - PASSIVE BUZZER
// ==============================================

void setBuzzer(bool on) {

  if (!BUZZER_ENABLED) {
    buzzerState = false;
    return;
  }

  // Jangan restart tone di setiap iterasi loop.
  if (on == buzzerState) return;

  buzzerState = on;

  if (on) {
    // tone() menghasilkan gelombang kotak untuk passive buzzer.
    tone(BUZZER_PIN, BUZZER_FREQUENCY);
  } else {
    noTone(BUZZER_PIN);
    digitalWrite(BUZZER_PIN, LOW);
  }
}


void updateBuzzer() {

  if (!BUZZER_ENABLED) {
    setBuzzer(false);
    return;
  }

  unsigned long t = millis();
  bool beep = false;

  if (systemTripped) {

    // Alarm safety trip: bunyi 200 ms, jeda 50 ms (lebih rapat/intens).
    beep = (t % TRIP_BEEP_PERIOD) < TRIP_BEEP_ON;

  } else if (warningActive) {

    // Peringatan awal: bunyi 100 ms setiap 1,2 detik.
    beep = (t % WARNING_BEEP_PERIOD) < WARNING_BEEP_ON;
  }

  setBuzzer(beep);
}


// ==============================================
// 9. MPU6050 I2C
// ==============================================

void writeMPU(byte reg, byte value) {

  Wire.beginTransmission(MPU_ADDR);

  Wire.write(reg);
  Wire.write(value);

  Wire.endTransmission();
}


bool readRegister(byte reg, byte &value) {

  Wire.beginTransmission(MPU_ADDR);

  Wire.write(reg);

  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom(
    (uint8_t)MPU_ADDR,
    (uint8_t)1
  ) != 1) {
    return false;
  }

  value = Wire.read();

  return true;
}


int16_t readWord() {

  byte hi = Wire.read();
  byte lo = Wire.read();

  return (int16_t)(
    ((uint16_t)hi << 8) | lo
  );
}


// ==============================================
// 10. READ MPU6050
// ==============================================

bool readMPU(
  float &accelMag,
  float &gyroMag,
  float &roll,
  float &pitch
) {

  Wire.beginTransmission(MPU_ADDR);

  Wire.write(0x3B);

  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom(
    (uint8_t)MPU_ADDR,
    (uint8_t)14
  ) != 14) {
    return false;
  }

  int16_t rawAx = readWord();
  int16_t rawAy = readWord();
  int16_t rawAz = readWord();

  readWord();

  int16_t rawGx = readWord();
  int16_t rawGy = readWord();
  int16_t rawGz = readWord();


  // Accelerometer +/- 8g

  float ax = rawAx / 4096.0;
  float ay = rawAy / 4096.0;
  float az = rawAz / 4096.0;


  // Gyroscope +/- 500 dps

  float gx = rawGx / 65.5;
  float gy = rawGy / 65.5;
  float gz = rawGz / 65.5;


  accelMag = sqrt(
    ax * ax +
    ay * ay +
    az * az
  );

  gyroMag = sqrt(
    gx * gx +
    gy * gy +
    gz * gz
  );


  roll = atan2(
    ay,
    az
  ) * 180.0 / PI;


  pitch = atan2(
    -ax,
    sqrt(ay * ay + az * az)
  ) * 180.0 / PI;

  return true;
}


// ==============================================
// 11. INITIALIZE MPU6050
// ==============================================

bool initMPU() {

  byte whoAmI = 0;

  if (!readRegister(0x75, whoAmI)) {
    return false;
  }

  if (whoAmI != 0x68) {
    return false;
  }

  writeMPU(0x6B, 0x00);

  writeMPU(0x1C, 0x10);

  writeMPU(0x1B, 0x08);

  writeMPU(0x1A, 0x03);

  delay(100);

  return true;
}


// ==============================================
// 12. CALIBRATION
// ==============================================

bool calibrateIMU() {

  Serial.println();
  Serial.println("==============================");
  Serial.println("KALIBRASI MPU6050");
  Serial.println("Dummy harus diam di dudukan");
  Serial.println("==============================");

  float sumRoll = 0;
  float sumPitch = 0;

  int samples = 0;

  for (int i = 0; i < 40; i++) {

    // Pastikan dummy tetap di dudukan
    if (digitalRead(BTN_PRESENCE) != LOW) {

      Serial.println("KALIBRASI DIBATALKAN");

      return false;
    }

    float a, g, r, p;

    if (readMPU(a, g, r, p)) {

      sumRoll += r;
      sumPitch += p;

      samples++;
    }

    delay(20);
  }

  if (samples < 30) {

    Serial.println("KALIBRASI GAGAL");

    return false;
  }

  baselineRoll = sumRoll / samples;
  baselinePitch = sumPitch / samples;

  Serial.println("KALIBRASI BERHASIL");

  Serial.print("ROLL: ");
  Serial.println(baselineRoll, 1);

  Serial.print("PITCH: ");
  Serial.println(baselinePitch, 1);

  return true;
}


// ==============================================
// 13. ANGLE DIFFERENCE
// ==============================================

float angleDifference(float a, float b) {

  float d = fmodf(
    a - b + 540.0,
    360.0
  ) - 180.0;

  return fabsf(d);
}


// ==============================================
// 14. WI-FI + MQTT
// ==============================================

const char* getSystemState() {

  if (systemTripped) return "tripped";
  if (stopLatched) return "stopped";
  if (systemArmed) return "active";
  if (isPressed(btnPresence)) return "idle";

  return "not_armed";
}


void publishEvent(const char* eventName) {

  if (!mqttClient.connected()) return;

  char payload[256];

  snprintf(
    payload,
    sizeof(payload),
    "{\"device_id\":\"%s\",\"event\":\"%s\",\"system_state\":\"%s\",\"relay_active\":%d}",
    DEVICE_ID,
    eventName,
    getSystemState(),
    relayCommanded ? 1 : 0
  );

  mqttClient.publish(TOPIC_EVENT, payload, false);
}


void publishStatus() {

  if (!mqttClient.connected()) return;

  char payload[320];

  snprintf(
    payload,
    sizeof(payload),
    "{\"device_id\":\"%s\",\"online\":true,\"system_state\":\"%s\",\"relay_active\":%d,\"buzzer_active\":%d,\"presence_detected\":%d,\"wifi_rssi\":%d}",
    DEVICE_ID,
    getSystemState(),
    relayCommanded ? 1 : 0,
    buzzerState ? 1 : 0,
    isPressed(btnPresence) ? 1 : 0,
    WiFi.RSSI()
  );

  mqttClient.publish(TOPIC_STATUS, payload, true);
}


void publishTelemetry() {

  if (!mqttClient.connected() || !imuOK) return;

  float accelMag;
  float gyroMag;
  float roll;
  float pitch;

  if (!readMPU(accelMag, gyroMag, roll, pitch)) {
    return;
  }

  char payload[384];

  snprintf(
    payload,
    sizeof(payload),
    "{\"device_id\":\"%s\",\"roll\":%.2f,\"pitch\":%.2f,\"accel_mag\":%.3f,\"gyro_mag\":%.3f,\"system_state\":\"%s\",\"relay_active\":%d,\"buzzer_active\":%d,\"presence_detected\":%d,\"wifi_rssi\":%d}",
    DEVICE_ID,
    roll,
    pitch,
    accelMag,
    gyroMag,
    getSystemState(),
    relayCommanded ? 1 : 0,
    buzzerState ? 1 : 0,
    isPressed(btnPresence) ? 1 : 0,
    WiFi.RSSI()
  );

  mqttClient.publish(TOPIC_TELEMETRY, payload, false);
}


void mqttCallback(char* topic, byte* payload, unsigned int length) {

  if (strcmp(topic, TOPIC_COMMAND) != 0) return;

  String command;

  for (unsigned int i = 0; i < length; i++) {
    command += (char)payload[i];
  }

  command.trim();
  command.toUpperCase();

  // Hanya perintah STOP yang diterima.
  // Tidak ada perintah MQTT untuk menyalakan relay/pemanas.
  if (
    command == "STOP" ||
    (command.indexOf("\"COMMAND\"") >= 0 &&
     command.indexOf("STOP") >= 0)
  ) {
    remoteStopRequested = true;
  } else {
    Serial.print("MQTT COMMAND DIABAIKAN: ");
    Serial.println(command);
  }
}


void initNetwork() {

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);

  Serial.println();
  Serial.println("MENGHUBUNGKAN WI-FI...");

  WiFi.begin(ssid, password);

  unsigned long startedAt = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startedAt < 15000
  ) {
    delay(250);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println();
    Serial.println("WI-FI CONNECTED");

    Serial.print("IP ESP32: ");
    Serial.println(WiFi.localIP());

    Serial.print("RSSI: ");
    Serial.println(WiFi.RSSI());

  } else {

    Serial.println();
    Serial.println("WI-FI BELUM TERHUBUNG");
    Serial.println("Sistem keselamatan tetap berjalan lokal.");
  }

  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setKeepAlive(30);
  mqttClient.setSocketTimeout(3);
  mqttClient.setBufferSize(512);
}


void maintainMqtt() {

  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {

    if (now - lastWifiRetry >= 10000) {

      lastWifiRetry = now;

      Serial.println("WI-FI TERPUTUS, MENCOBA KONEKSI ULANG...");
      WiFi.reconnect();
    }

    return;
  }

  if (mqttClient.connected()) {
    mqttClient.loop();
    return;
  }

  // Koneksi ulang MQTT dapat menunggu socket.
  // Jangan lakukan reconnect saat sistem sedang aktif/relay diperintah ON.
  // Prioritas utama tetap loop keselamatan lokal.
  if (systemArmed) return;

  if (now - lastMqttAttempt < 5000) return;

  lastMqttAttempt = now;

  char clientId[48];
  char willPayload[160];

  snprintf(
    clientId,
    sizeof(clientId),
    "SmartIron-IRON-001-%08lX",
    (unsigned long)(uint32_t)ESP.getEfuseMac()
  );

  snprintf(
    willPayload,
    sizeof(willPayload),
    "{\"device_id\":\"%s\",\"online\":false,\"system_state\":\"offline\"}",
    DEVICE_ID
  );

  Serial.println("MENGHUBUNGKAN MQTT...");

  bool connected = mqttClient.connect(
    clientId,
    mqtt_user,
    mqtt_password,
    TOPIC_STATUS,
    1,
    true,
    willPayload
  );

  if (connected) {

    Serial.println("MQTT CONNECTED");

    mqttClient.subscribe(TOPIC_COMMAND, 1);

    publishStatus();
    publishEvent("MQTT_CONNECTED");

  } else {

    Serial.print("MQTT GAGAL, STATE: ");
    Serial.println(mqttClient.state());
  }
}


void serviceMqttPublishing(unsigned long now) {

  if (!mqttClient.connected()) return;

  if (now - lastTelemetryPublish >= 1000) {

    lastTelemetryPublish = now;
    publishTelemetry();
  }

  if (now - lastStatusPublish >= 5000) {

    lastStatusPublish = now;
    publishStatus();
  }
}


// ==============================================
// 15. SAFETY TRIP
// ==============================================

void safetyTrip(const char* reason) {

  if (systemTripped) return;

  systemTripped = true;

  systemArmed = false;

  warningActive = false;

  setRelay(false);

  Serial.println();
  Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!");
  Serial.println("      SAFETY TRIP       ");
  Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!");

  Serial.print("PENYEBAB: ");
  Serial.println(reason);

  Serial.println("RELAY OFF");

  Serial.println("Kembalikan dummy ke dudukan.");

  publishEvent("SAFETY_TRIP");
}


// ==============================================
// 15. SETUP
// ==============================================

void setup() {

  Serial.begin(115200);

  delay(500);

  Serial.println();
  Serial.println("================================");
  Serial.println(" SMART IRON SAFETY STAND");
  Serial.println(" AUTO ACTIVATION MODE");
  Serial.println("================================");


  // Relay default OFF
  pinMode(RELAY_PIN, OUTPUT);

  setRelay(false);


  // Passive buzzer
  pinMode(BUZZER_PIN, OUTPUT);
  noTone(BUZZER_PIN);
  digitalWrite(BUZZER_PIN, LOW);


  // Buttons
  initButton(btnPresence);
  initButton(btnStop);
  initButton(btnConfirm);


  // I2C
  Wire.begin(SDA_PIN, SCL_PIN);

  Wire.setClock(100000);

  delay(100);


  // MPU6050
  imuOK = initMPU();

  if (imuOK) {

    Serial.println("MPU6050: OK");

  } else {

    Serial.println("MPU6050: ERROR");

    Serial.println("AUTO ACTIVATION DINONAKTIFKAN");
  }


  lastParked = isPressed(btnPresence);

  parkedSince = millis();

  calibrationPending = true;


  if (lastParked) {

    Serial.println("DUMMY BERADA DI DUDUKAN");

    Serial.println("MENUNGGU KALIBRASI");

  } else {

    Serial.println("DUMMY SEDANG DIANGKAT");

    Serial.println("LETAKKAN DI DUDUKAN DAHULU");
  }

  Serial.println("--------------------------------");
  Serial.println("SISTEM AUTO MODE SIAP");
  Serial.println("--------------------------------");

  // Jaringan tidak mengendalikan keselamatan lokal.
  // Jika Wi-Fi/MQTT gagal, sistem lokal tetap berjalan.
  initNetwork();
}


// ==============================================
// 16. MAIN LOOP
// ==============================================

void loop() {

  unsigned long now = millis();

  // MQTT diproses setiap iterasi; koneksi ulang dilakukan berkala.
  maintainMqtt();


  // Update buttons
  updateButton(btnPresence);
  updateButton(btnStop);
  updateButton(btnConfirm);


  bool parked = isPressed(btnPresence);

  // Perintah MQTT hanya boleh meminta STOP.
  if (remoteStopRequested) {

    remoteStopRequested = false;

    setRelay(false);

    if (!parked) {

      stopLatched = true;
      systemArmed = false;
      warningActive = false;

      setBuzzer(false);

      Serial.println();
      Serial.println("REMOTE STOP DARI MQTT");
      Serial.println("RELAY OFF");
      Serial.println("Kembalikan dummy ke dudukan untuk reset.");

      publishEvent("REMOTE_STOP");

    } else {

      Serial.println("REMOTE STOP DITERIMA SAAT DUMMY DI DUDUKAN");
      publishEvent("REMOTE_STOP_WHILE_PARKED");
    }
  }


  // --------------------------------------------
  // PRESENCE CHANGE DETECTION
  // --------------------------------------------

  if (parked != lastParked) {

    lastParked = parked;

    if (parked) {

      // Dummy kembali ke dudukan

      Serial.println();
      Serial.println("==============================");
      Serial.println("DUMMY KEMBALI KE DUDUKAN");
      Serial.println("==============================");

      systemArmed = false;
      systemTripped = false;
      warningActive = false;

      stopLatched = false;

      baselineValid = false;
      calibrationPending = true;

      parkedSince = now;

      lastActivity = now;

      tiltSince = 0;
      shockCount = 0;

      setRelay(false);
      setBuzzer(false);

      Serial.println("RELAY OFF");
      Serial.println("SISTEM SIAP UNTUK KALIBRASI");

      publishEvent("DUMMY_PARKED");

    } else {

      // Dummy diangkat

      Serial.println();
      Serial.println("==============================");
      Serial.println("DUMMY DIANGKAT");
      Serial.println("==============================");

      if (
        imuOK &&
        baselineValid &&
        !stopLatched &&
        !systemTripped
      ) {

        systemArmed = true;

        warningActive = false;

        lastActivity = now;

        liftedAt = now;

        lastSensorRead = now;

        sensorErrors = 0;

        shockCount = 0;

        tiltSince = 0;

        Serial.println("AUTO ACTIVATION BERHASIL");

        Serial.println("MPU6050 MONITORING AKTIF");

        Serial.println("TIMER DIMULAI");

        setRelay(true);

        publishEvent("DUMMY_LIFTED");

      } else {

        systemArmed = false;

        setRelay(false);

        if (!imuOK) {
          Serial.println("ERROR: MPU6050 TIDAK SIAP");
        } else if (!baselineValid) {
          Serial.println("ERROR: KALIBRASI BELUM SELESAI");
        } else {
          Serial.println("SISTEM DIKUNCI");
          Serial.println("Kembalikan dummy ke dudukan.");
        }
      }
    }
  }


  // --------------------------------------------
  // CALIBRATION WHILE PARKED
  // --------------------------------------------

  if (
    parked &&
    calibrationPending &&
    now - parkedSince >= CALIBRATION_WAIT
  ) {

    if (imuOK) {

      if (calibrateIMU()) {

        baselineValid = true;

        calibrationPending = false;

        Serial.println();
        Serial.println("SISTEM SIAP AUTO ACTIVATION");

        Serial.println("Angkat dummy untuk mengaktifkan.");

      } else {

        baselineValid = false;

        parkedSince = millis();
      }

    } else {

      calibrationPending = false;

      Serial.println("MPU6050 TIDAK TERSEDIA");
    }
  }


  // --------------------------------------------
  // STOP BUTTON
  // --------------------------------------------

  if (takePress(btnStop)) {

    if (systemArmed && !parked) {

      stopLatched = true;

      systemArmed = false;

      warningActive = false;

      setRelay(false);

      setBuzzer(false);

      Serial.println();
      Serial.println("STOP MANUAL");

      Serial.println("RELAY OFF");

      Serial.println("Kembalikan dummy ke dudukan untuk reset.");

      publishEvent("MANUAL_STOP");

    } else {

      Serial.println("STOP: SISTEM TIDAK SEDANG AKTIF");
    }
  }


  // --------------------------------------------
  // CONFIRM BUTTON
  // --------------------------------------------

  if (takePress(btnConfirm)) {

    if (
      systemArmed &&
      !parked &&
      !systemTripped
    ) {

      lastActivity = millis();

      warningActive = false;

      Serial.println();
      Serial.println("MASIH DIPAKAI: OK");

      Serial.println("TIMER DIRESET KE 0");

    } else {

      Serial.println("KONFIRMASI TIDAK DIPROSES");
    }
  }


  // Kirim telemetry/status tanpa mengubah alur safety lokal.
  serviceMqttPublishing(now);


  // --------------------------------------------
  // PARKED CONDITION
  // --------------------------------------------

  if (parked) {

    setRelay(false);

    setBuzzer(false);

    delay(5);

    return;
  }


  // --------------------------------------------
  // NOT ARMED OR LOCKED
  // --------------------------------------------

  if (
    !systemArmed ||
    systemTripped ||
    stopLatched
  ) {

    setRelay(false);

    updateBuzzer();

    delay(5);

    return;
  }


  // --------------------------------------------
  // RELAY ON WHEN LIFTED
  // --------------------------------------------

  setRelay(true);


  // --------------------------------------------
  // MPU6050 MONITORING
  // --------------------------------------------

  now = millis();

  if (now - lastSensorRead >= SENSOR_INTERVAL) {

    lastSensorRead = now;

    float accelMag;
    float gyroMag;
    float roll;
    float pitch;


    if (!readMPU(
      accelMag,
      gyroMag,
      roll,
      pitch
    )) {

      sensorErrors++;

      if (sensorErrors >= 3) {

        safetyTrip("MPU6050 TIDAK MERESPONS");

        updateBuzzer();

        return;
      }

    } else {

      sensorErrors = 0;


      // ----------------------------------------
      // FALL / SHOCK INDICATION
      // ----------------------------------------

      // Hindari pembacaan benturan saat
      // dummy baru saja diangkat.

      if (now - liftedAt > 1500) {

        if (
          accelMag > 3.0 ||
          accelMag < 0.35
        ) {

          shockCount++;

        } else {

          shockCount = 0;
        }

        if (shockCount >= 3) {

          safetyTrip("INDIKASI BENTURAN / JATUH");

          updateBuzzer();

          return;
        }
      }


      // ----------------------------------------
      // EXTREME TILT DETECTION
      // ----------------------------------------

      if (now - liftedAt > 1000) {

        float deltaRoll = angleDifference(
          roll,
          baselineRoll
        );

        float deltaPitch = angleDifference(
          pitch,
          baselinePitch
        );

        float tilt = fmaxf(
          deltaRoll,
          deltaPitch
        );


        if (tilt > TILT_LIMIT) {

          if (tiltSince == 0) {
            tiltSince = now;
          }

          if (
            now - tiltSince >= TILT_HOLD_TIME
          ) {

            safetyTrip("KEMIRINGAN EKSTREM");

            updateBuzzer();

            return;
          }

        } else {

          tiltSince = 0;
        }
      }


      // ----------------------------------------
      // MOVEMENT DETECTION
      // ----------------------------------------

      bool movementDetected = (

        fabsf(accelMag - 1.0) > ACCEL_THRESHOLD

        ||

        gyroMag > GYRO_THRESHOLD
      );


      if (movementDetected) {

        lastActivity = now;

        if (warningActive) {

          warningActive = false;

          Serial.println();

          Serial.println("AKTIVITAS TERDETEKSI");

          Serial.println("WARNING DIBATALKAN");

          Serial.println("TIMER KEMBALI KE 0");
        }
      }


      // SENSOR DEBUG
      if (now - lastSensorLog >= 1000) {

        lastSensorLog = now;

        Serial.print("ACCEL: ");
        Serial.print(accelMag, 2);

        Serial.print(" g | GYRO: ");
        Serial.print(gyroMag, 2);

        Serial.print(" dps | ROLL: ");
        Serial.print(roll, 1);

        Serial.print(" | PITCH: ");
        Serial.println(pitch, 1);
      }
    }
  }


  // --------------------------------------------
  // IDLE TIMER
  // --------------------------------------------

  now = millis();

  unsigned long idleTime = now - lastActivity;


  // TIMER DEBUG

  if (now - lastTimerLog >= 1000) {

    lastTimerLog = now;

    Serial.print("TIDAK ADA GERAKAN: ");

    Serial.print(idleTime / 1000);

    Serial.println(" detik");
  }


  // --------------------------------------------
  // WARNING AFTER 15 SECONDS
  // --------------------------------------------

  if (idleTime >= WARNING_TIME) {

    if (!warningActive) {

      warningActive = true;

      Serial.println();
      Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!");
      Serial.println("       WARNING         ");
      Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!");

      Serial.println("TIDAK ADA GERAKAN 15 DETIK");

      Serial.println("TEKAN MASIH DIPAKAI");

      if (BUZZER_ENABLED) {
        Serial.println("BUZZER PASSIVE: PERINGATAN AWAL AKTIF");
      } else {
        Serial.println("BUZZER TIDAK DIAKTIFKAN");
      }
    }
  }


  // --------------------------------------------
  // SAFETY TRIP AFTER 25 SECONDS
  // --------------------------------------------

  if (idleTime >= TRIP_TIME) {

    safetyTrip("TIDAK ADA GERAKAN / KONFIRMASI 25 DETIK");

    updateBuzzer();

    return;
  }


  // --------------------------------------------
  // BUZZER UPDATE
  // --------------------------------------------

  updateBuzzer();

  delay(5);
}