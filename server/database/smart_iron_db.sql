-- Skema database MySQL Smart Iron Safety Stand
-- Lima tabel: devices (induk), telemetry, events, commands (1:N), device_status (1:1).
-- Jalankan:  mysql -u root -p < smart_iron_db.sql

CREATE DATABASE IF NOT EXISTS smart_iron_db
  DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_0900_ai_ci;
USE smart_iron_db;

CREATE TABLE IF NOT EXISTS devices (
  device_id        VARCHAR(32)  NOT NULL,
  device_name      VARCHAR(100) NOT NULL,
  firmware_version VARCHAR(30)  DEFAULT NULL,
  status           ENUM('online','offline') DEFAULT 'offline',
  last_seen        DATETIME(3)  DEFAULT NULL,
  created_at       TIMESTAMP    DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (device_id)
) ENGINE=InnoDB;

-- Pembacaan sensor berkala. temperature_c adalah suhu chip MPU6050, bukan suhu setrika.
CREATE TABLE IF NOT EXISTS telemetry (
  id            BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  device_id     VARCHAR(32)  NOT NULL,
  roll          DECIMAL(8,3) DEFAULT NULL,
  pitch         DECIMAL(8,3) DEFAULT NULL,
  accel_mag     DECIMAL(8,3) DEFAULT NULL,
  gyro_mag      DECIMAL(8,3) DEFAULT NULL,
  accel_x       DECIMAL(8,3) DEFAULT NULL,
  accel_y       DECIMAL(8,3) DEFAULT NULL,
  accel_z       DECIMAL(8,3) DEFAULT NULL,
  gyro_x        DECIMAL(8,3) DEFAULT NULL,
  gyro_y        DECIMAL(8,3) DEFAULT NULL,
  gyro_z        DECIMAL(8,3) DEFAULT NULL,
  temperature_c DECIMAL(6,2) DEFAULT NULL,
  recorded_at   DATETIME(3)  DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (id),
  KEY idx_telemetry_device (device_id),
  CONSTRAINT telemetry_ibfk_1 FOREIGN KEY (device_id) REFERENCES devices (device_id)
) ENGINE=InnoDB;

-- Riwayat kejadian dari topik smartiron/<device>/event.
CREATE TABLE IF NOT EXISTS events (
  event_id    BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  device_id   VARCHAR(32)  NOT NULL,
  event_type  VARCHAR(40)  NOT NULL,
  severity    ENUM('info','warning','critical') DEFAULT 'info',
  message     VARCHAR(255) DEFAULT NULL,
  event_data  JSON         DEFAULT NULL,
  recorded_at DATETIME(3)  DEFAULT CURRENT_TIMESTAMP(3),
  PRIMARY KEY (event_id),
  KEY idx_event_time (device_id, recorded_at),
  CONSTRAINT events_ibfk_1 FOREIGN KEY (device_id) REFERENCES devices (device_id)
) ENGINE=InnoDB;

-- Status terakhir tiap perangkat (satu baris per perangkat).
CREATE TABLE IF NOT EXISTS device_status (
  device_id         VARCHAR(32) NOT NULL,
  system_state      VARCHAR(40) DEFAULT NULL,
  relay_active      TINYINT(1)  DEFAULT NULL,
  buzzer_active     TINYINT(1)  DEFAULT NULL,
  presence_detected TINYINT(1)  DEFAULT NULL,
  wifi_rssi         SMALLINT    DEFAULT NULL,
  updated_at        TIMESTAMP   DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (device_id),
  CONSTRAINT device_status_ibfk_1 FOREIGN KEY (device_id) REFERENCES devices (device_id)
) ENGINE=InnoDB;

-- Perintah jarak jauh dari dashboard (hanya STOP yang diterima ESP32).
CREATE TABLE IF NOT EXISTS commands (
  command_id      BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
  device_id       VARCHAR(32) NOT NULL,
  command_type    VARCHAR(40) NOT NULL,
  command_payload JSON        DEFAULT NULL,
  command_status  ENUM('queued','sent','acknowledged','rejected','timeout') DEFAULT 'queued',
  requested_at    TIMESTAMP   DEFAULT CURRENT_TIMESTAMP,
  acknowledged_at DATETIME(3) DEFAULT NULL,
  PRIMARY KEY (command_id),
  KEY idx_commands_device (device_id),
  CONSTRAINT commands_ibfk_1 FOREIGN KEY (device_id) REFERENCES devices (device_id)
) ENGINE=InnoDB;

-- Data awal perangkat.
INSERT IGNORE INTO devices (device_id, device_name)
VALUES ('IRON-001', 'Smart Iron Safety Stand');
