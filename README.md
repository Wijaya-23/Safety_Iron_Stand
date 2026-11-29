# Smart Iron Safety Stand

**Tema proyek:** Tema 48 — Smart Iron Safety Stand
Proyek Akhir Praktikum Internet of Things, Informatika UPN "Veteran" Yogyakarta, 2026.

## Deskripsi

Smart Iron Safety Stand adalah dudukan setrika berbasis ESP32 yang mengawasi setrika lewat
sensor gerak MPU6050 di dalam setrika dan tombol kehadiran di tatakan. Sistem
memperingatkan pengguna saat setrika ditinggal diam, lalu memutus listrik lewat relay bila
tidak ada respons, atau seketika saat setrika miring, jatuh, maupun sensornya terlepas.
Status, telemetri, dan kejadian dikirim lewat MQTT ke dashboard Node-RED dan disimpan di
MySQL. Dashboard hanya bisa menghentikan (STOP), tidak bisa menyalakan listrik.

![Prototipe](docs/images/prototipe.jpg)

Cara kerja singkat:

1. Setrika diletakkan di tatakan: relay mati, ESP32 mengkalibrasi posisi acuan (40 sampel).
2. Setrika diangkat: relay menyala dan MPU6050 memantau gerak serta sudut.
3. Diam 15 detik: buzzer memberi peringatan. Gerakkan setrika atau tekan tombol **Masih dipakai** untuk mengulang hitungan.
4. Diam 25 detik, miring lebih dari 65°, jatuh/benturan, sensor gagal dibaca, atau tombol **STOP**: relay putus dan sistem terkunci sampai setrika dikembalikan ke tatakan.

Semua keputusan pengaman diambil di ESP32, sehingga tetap berjalan walau WiFi terputus.

## Struktur repositori

```
firmware/smart_iron_stand/   Program utama ESP32
  smart_iron_stand.ino
  secrets.example.h          Contoh kredensial WiFi & MQTT (salin menjadi secrets.h)
tests/                       Program pengujian tiap komponen
  01_cek_pin_i2c/            Cek level pin SDA/SCL
  02_i2c_scanner/            Mencari alamat I2C MPU6050
  03_mpu6050/                Membaca akselerometer, giroskop, roll/pitch, suhu chip
  04_tombol/                 Uji tombol tanpa debounce (bounce & kontak longgar)
  05_deteksi_miring/         Uji awal deteksi miring
  06_buzzer/                 Uji buzzer dan pola bunyi
  07_relay/                  Uji modul relay aktif-LOW
server/
  mosquitto/mosquitto.conf   Konfigurasi broker MQTT
  database/smart_iron_db.sql Skema database MySQL (5 tabel)
  node-red/                  Flow dashboard Node-RED
docs/images/                 Arsitektur, flowchart, wiring, datastream, skema database
```

## Perangkat keras dan pin

| Komponen | Pin ESP32 |
|---|---|
| MPU6050 (GY-521) SDA / SCL | GPIO 21 / GPIO 22 (alamat 0x68, AD0 ke GND) |
| Tombol kehadiran (di bawah tatakan) | GPIO 26 |
| Tombol STOP | GPIO 4 |
| Tombol Masih dipakai | GPIO 16 |
| Relay 1 kanal (aktif-LOW) | GPIO 13 |
| Buzzer | GPIO 19 |

Semua tombol memakai `INPUT_PULLUP` (disambung ke GPIO dan GND). Diagram lengkap ada di
[`docs/images/wiring.png`](docs/images/wiring.png).

## Menjalankan program

### Firmware ESP32

1. Arduino IDE 2.x dengan board package **esp32 by Espressif**, board **ESP32 Dev Module**.
2. Pasang library **PubSubClient** (Nick O'Leary) lewat Library Manager. `Wire` dan `WiFi` sudah bawaan.
3. Di folder `firmware/smart_iron_stand/`, salin `secrets.example.h` menjadi `secrets.h`, lalu isi nama dan password WiFi, IP laptop yang menjalankan Mosquitto, serta username dan password MQTT.
4. Buka `smart_iron_stand.ino`, unggah ke ESP32, dan buka Serial Monitor pada 115200 baud.

Program pengujian di folder `tests/` tidak membutuhkan kredensial. Buka satu sketsa, unggah,
lalu lihat hasilnya di Serial Monitor (115200 baud).

### Server (laptop)

1. **MySQL:** `mysql -u root -p < server/database/smart_iron_db.sql`
2. **Mosquitto:** buat berkas password dengan `mosquitto_passwd`, lalu jalankan
   `mosquitto -c server/mosquitto/mosquitto.conf -v`.
3. **Node-RED:** impor `server/node-red/flows.json`, isi kredensial broker MQTT dan MySQL,
   lalu deploy. Dashboard dibuka di `http://localhost:1880/dashboard`.

ESP32 dan laptop harus berada di jaringan WiFi yang sama.

## Topik MQTT

| Topik | Arah | Isi |
|---|---|---|
| `smartiron/IRON-001/telemetry` | ESP32 → server | Roll, pitch, percepatan, rotasi, status, relay, buzzer, sinyal WiFi; tiap 1 detik |
| `smartiron/IRON-001/status` | ESP32 → server | Status sistem tiap 5 detik (retained); juga Last Will saat perangkat terputus |
| `smartiron/IRON-001/event` | ESP32 → server | DUMMY_LIFTED, DUMMY_PARKED, SAFETY_TRIP, MANUAL_STOP, REMOTE_STOP, dll. |
| `smartiron/IRON-001/command` | Dashboard → ESP32 | Hanya `STOP` |

## Tim

| Nama | NIM |
|---|---|
| Joeseca Daniel | 123240007 |
| Artsetya Evan Justine Wijaya | 123240169 |
| Sopian Prawira Panjahitan | 123240103 |

Video demonstrasi: https://youtu.be/JitkJ14-1gE

> Prototipe ini diuji dengan setrika tiruan dan bukan perangkat keselamatan bersertifikasi.
