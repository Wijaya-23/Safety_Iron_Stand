// Contoh berkas kredensial.
// 1. Salin berkas ini menjadi "secrets.h" di folder yang sama.
// 2. Isi nilai di bawah sesuai jaringan dan broker MQTT yang dipakai.
// secrets.h sudah tercantum di .gitignore, jadi tidak ikut terunggah.

#pragma once

const char* ssid = "NAMA_WIFI";
const char* password = "PASSWORD_WIFI";

const char* mqtt_server = "192.168.1.10";  // IP laptop yang menjalankan Mosquitto
const int mqtt_port = 1883;
const char* mqtt_user = "USERNAME_MQTT";
const char* mqtt_password = "PASSWORD_MQTT";
