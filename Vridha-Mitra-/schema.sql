-- ============================================================================
-- VridhaMitra DBMS Schema (MySQL 8.0+)
-- Matches all queries executed by the C++ backend (backend/include/database.hpp)
-- ============================================================================

CREATE DATABASE IF NOT EXISTS vridhamitra
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE vridhamitra;

-- 1. Core Users Table
CREATE TABLE IF NOT EXISTS users (
    user_id    INT AUTO_INCREMENT PRIMARY KEY,
    first_name VARCHAR(100) NOT NULL,
    last_name  VARCHAR(100) NOT NULL,
    email      VARCHAR(255) NOT NULL UNIQUE,
    mobile     VARCHAR(20)  NOT NULL,
    password   VARCHAR(255) NOT NULL,
    role       VARCHAR(50)  NOT NULL DEFAULT 'veteran',
    created_at TIMESTAMP    DEFAULT CURRENT_TIMESTAMP
);

-- 2. Veteran Medical & Identity Details Table
CREATE TABLE IF NOT EXISTS veteran_details (
    detail_id         INT AUTO_INCREMENT PRIMARY KEY,
    user_id           INT NOT NULL UNIQUE,
    age               INT NULL,
    gender            VARCHAR(20) NULL,
    blood_group       VARCHAR(10) NULL,
    emergency_contact VARCHAR(20) NULL,
    aadhaar_number    VARCHAR(20) NULL,
    CONSTRAINT fk_veteran_user
        FOREIGN KEY (user_id) REFERENCES users(user_id)
        ON DELETE CASCADE
);

-- 3. Emergency SOS Incident Logs Table
CREATE TABLE IF NOT EXISTS sos_logs (
    log_id     INT AUTO_INCREMENT PRIMARY KEY,
    veteran_id INT NOT NULL,
    latitude   DECIMAL(10, 7) NOT NULL,
    longitude  DECIMAL(10, 7) NOT NULL,
    status     ENUM('active', 'resolved') NOT NULL DEFAULT 'active',
    scanned_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_sos_veteran
        FOREIGN KEY (veteran_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    INDEX idx_sos_veteran_status (veteran_id, status, scanned_at)
);

-- 4. Active Emergency Dispatch View (used by GET /api/dashboard/status)
CREATE OR REPLACE VIEW active_emergency_dispatch AS
SELECT
    s.log_id,
    s.veteran_id,
    u.first_name,
    u.last_name,
    u.email,
    u.mobile,
    v.blood_group,
    v.emergency_contact,
    s.latitude,
    s.longitude,
    s.status,
    s.scanned_at
FROM sos_logs s
JOIN users u ON s.veteran_id = u.user_id
LEFT JOIN veteran_details v ON u.user_id = v.user_id
WHERE s.status = 'active';
