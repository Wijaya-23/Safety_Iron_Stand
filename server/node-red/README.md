# Flow Node-RED

Taruh hasil ekspor flow Node-RED di folder ini dengan nama `flows.json`.

Cara ekspor di Node-RED:

1. Buka menu ☰ di kanan atas, pilih **Export**.
2. Pilih **all flows**, format JSON, lalu **Download**.
3. Simpan sebagai `server/node-red/flows.json`.

Ekspor bawaan Node-RED tidak menyertakan username dan password broker MQTT
maupun MySQL (tersimpan terpisah di `flows_cred.json`). Jangan unggah
`flows_cred.json`. Setelah flow diimpor di komputer lain, isi ulang kredensial
di node konfigurasi MQTT broker dan MySQL.

Node tambahan yang dibutuhkan (Manage palette → Install):

- `@flowfuse/node-red-dashboard` (Dashboard 2.0)
- `node-red-node-mysql`

Topik yang dipakai:

| Topik | Arah | Isi |
|---|---|---|
| `smartiron/IRON-001/telemetry` | ESP32 → Node-RED | Data sensor tiap 1 detik |
| `smartiron/IRON-001/status` | ESP32 → Node-RED | Status tiap 5 detik (retained) dan Last Will saat terputus |
| `smartiron/IRON-001/event` | ESP32 → Node-RED | Kejadian: DUMMY_LIFTED, DUMMY_PARKED, SAFETY_TRIP, MANUAL_STOP, REMOTE_STOP, dll. |
| `smartiron/IRON-001/command` | Node-RED → ESP32 | Hanya perintah `STOP` |
