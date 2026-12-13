-- ============================================================================
-- VridhaMitra DBMS Schema (MySQL 8.0+)
-- Complete fresh-install schema matching the C++ backend and migrations/001_vridhamitra_enhancements.sql
-- ============================================================================

CREATE DATABASE IF NOT EXISTS vridhamitra
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE vridhamitra;

-- 1. Core Users Table (supports veteran, caretaker, admin, and legacy roles)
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

-- 2. Veteran Medical, Identity & Location Details Table
CREATE TABLE IF NOT EXISTS veteran_details (
    detail_id          INT AUTO_INCREMENT PRIMARY KEY,
    user_id            INT NOT NULL UNIQUE,
    age                INT NULL,
    gender             VARCHAR(20) NULL,
    blood_group        VARCHAR(10) NULL,
    emergency_contact  VARCHAR(20) NULL,
    aadhaar_number     VARCHAR(20) NULL,
    medical_conditions TEXT NULL,
    allergies          VARCHAR(255) NULL,
    state              VARCHAR(80) NULL DEFAULT 'Maharashtra',
    district           VARCHAR(80) NULL DEFAULT 'Pune',
    city               VARCHAR(80) NULL DEFAULT 'Pune',
    area               VARCHAR(100) NULL DEFAULT 'Camp',
    CONSTRAINT fk_veteran_user
        FOREIGN KEY (user_id) REFERENCES users(user_id)
        ON DELETE CASCADE
);

-- 3. Emergency SOS Incident Logs Table
CREATE TABLE IF NOT EXISTS sos_logs (
    log_id          INT AUTO_INCREMENT PRIMARY KEY,
    veteran_id      INT NOT NULL,
    latitude        DECIMAL(10, 7) NOT NULL,
    longitude       DECIMAL(10, 7) NOT NULL,
    status          ENUM('active', 'acknowledged', 'resolved') NOT NULL DEFAULT 'active',
    trigger_source  ENUM('manual', 'nfc', 'qr') NOT NULL DEFAULT 'manual',
    severity        ENUM('critical', 'high', 'medium') NOT NULL DEFAULT 'high',
    category        VARCHAR(80) NOT NULL DEFAULT 'Medical Emergency',
    notes           VARCHAR(255) NULL,
    scanned_at      TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    acknowledged_by INT NULL,
    acknowledged_at TIMESTAMP NULL,
    resolved_by     INT NULL,
    resolved_at     TIMESTAMP NULL,
    CONSTRAINT fk_sos_veteran
        FOREIGN KEY (veteran_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    INDEX idx_sos_veteran_status (veteran_id, status, scanned_at)
);

-- 4. Persistent User Sessions (Refresh Token Store)
CREATE TABLE IF NOT EXISTS user_sessions (
    session_id         CHAR(36)     PRIMARY KEY,
    user_id            INT          NOT NULL,
    refresh_token_hash CHAR(64)     NOT NULL UNIQUE,
    user_agent         VARCHAR(255) NULL,
    expires_at         TIMESTAMP    NOT NULL,
    revoked            BOOLEAN      NOT NULL DEFAULT FALSE,
    created_at         TIMESTAMP    NOT NULL DEFAULT CURRENT_TIMESTAMP,
    last_used_at       TIMESTAMP    NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_session_user
        FOREIGN KEY (user_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    INDEX idx_session_user_active (user_id, revoked, expires_at)
);

-- 5. Veteran-Caretaker Assignments
CREATE TABLE IF NOT EXISTS veteran_caretakers (
    assignment_id INT         AUTO_INCREMENT PRIMARY KEY,
    veteran_id    INT         NOT NULL,
    caretaker_id  INT         NOT NULL,
    relationship  VARCHAR(80) NOT NULL DEFAULT 'Primary Caretaker',
    is_primary    BOOLEAN     NOT NULL DEFAULT TRUE,
    is_active     BOOLEAN     NOT NULL DEFAULT TRUE,
    assigned_by   INT         NULL,
    assigned_at   TIMESTAMP   NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_vc_veteran
        FOREIGN KEY (veteran_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_vc_caretaker
        FOREIGN KEY (caretaker_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_vc_assigned_by
        FOREIGN KEY (assigned_by) REFERENCES users(user_id)
        ON DELETE SET NULL,
    UNIQUE KEY uq_vet_caretaker (veteran_id, caretaker_id),
    INDEX idx_vc_caretaker_active (caretaker_id, is_active),
    INDEX idx_vc_veteran_active (veteran_id, is_active)
);

-- 6. Person-Specific NFC & QR Identification Records (1 record per Veteran)
CREATE TABLE IF NOT EXISTS veteran_identifications (
    ident_id        INT          AUTO_INCREMENT PRIMARY KEY,
    veteran_id      INT          NOT NULL UNIQUE,
    nfc_tag_uid     VARCHAR(128) NULL UNIQUE,
    nfc_token_hash  CHAR(64)     NULL UNIQUE,
    nfc_status      ENUM('unassigned', 'active', 'deactivated') NOT NULL DEFAULT 'unassigned',
    qr_token_hash   CHAR(64)     NULL UNIQUE,
    qr_token_cipher VARCHAR(512) NULL,
    qr_token_prefix VARCHAR(16)  NULL,
    qr_status       ENUM('unassigned', 'active', 'revoked') NOT NULL DEFAULT 'unassigned',
    assigned_by     INT          NULL,
    nfc_assigned_at TIMESTAMP    NULL,
    qr_generated_at TIMESTAMP    NULL,
    updated_at      TIMESTAMP    NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    CONSTRAINT fk_ident_veteran
        FOREIGN KEY (veteran_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_ident_assigned_by
        FOREIGN KEY (assigned_by) REFERENCES users(user_id)
        ON DELETE SET NULL
);

-- 7. Caretaker & Admin Notifications
CREATE TABLE IF NOT EXISTS notifications (
    notification_id   INT          AUTO_INCREMENT PRIMARY KEY,
    event_id          INT          NOT NULL,
    recipient_user_id INT          NOT NULL,
    veteran_id        INT          NOT NULL,
    title             VARCHAR(150) NOT NULL,
    message           TEXT         NOT NULL,
    channel           ENUM('dashboard', 'webhook', 'email') NOT NULL DEFAULT 'dashboard',
    is_read           BOOLEAN      NOT NULL DEFAULT FALSE,
    read_at           TIMESTAMP    NULL,
    acknowledged_at   TIMESTAMP    NULL,
    created_at        TIMESTAMP    NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_notif_event
        FOREIGN KEY (event_id) REFERENCES sos_logs(log_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_notif_recipient
        FOREIGN KEY (recipient_user_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_notif_veteran
        FOREIGN KEY (veteran_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    INDEX idx_notif_recipient_unread (recipient_user_id, is_read, created_at)
);

-- 8. Persistent Notification Dispatch Queue (backs C++ Queue across restarts)
CREATE TABLE IF NOT EXISTS notification_jobs (
    job_id            INT          AUTO_INCREMENT PRIMARY KEY,
    notification_id   INT          NULL,
    event_id          INT          NOT NULL,
    recipient_user_id INT          NOT NULL,
    channel           ENUM('dashboard', 'webhook', 'email') NOT NULL DEFAULT 'dashboard',
    payload_json      TEXT         NOT NULL,
    status            ENUM('pending', 'processing', 'sent', 'failed') NOT NULL DEFAULT 'pending',
    attempts          INT          NOT NULL DEFAULT 0,
    max_attempts      INT          NOT NULL DEFAULT 3,
    last_error        VARCHAR(255) NULL,
    next_retry_at     TIMESTAMP    NOT NULL DEFAULT CURRENT_TIMESTAMP,
    created_at        TIMESTAMP    NOT NULL DEFAULT CURRENT_TIMESTAMP,
    processed_at      TIMESTAMP    NULL,
    CONSTRAINT fk_job_notif
        FOREIGN KEY (notification_id) REFERENCES notifications(notification_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_job_event
        FOREIGN KEY (event_id) REFERENCES sos_logs(log_id)
        ON DELETE CASCADE,
    CONSTRAINT fk_job_recipient
        FOREIGN KEY (recipient_user_id) REFERENCES users(user_id)
        ON DELETE CASCADE,
    INDEX idx_jobs_pending (status, next_retry_at, job_id)
);

-- 9. Active Emergency Dispatch View
CREATE OR REPLACE VIEW active_emergency_dispatch AS
SELECT
    s.log_id,
    s.veteran_id,
    u.first_name,
    u.last_name,
    u.email,
    u.mobile,
    v.age,
    v.gender,
    v.blood_group,
    v.emergency_contact,
    v.medical_conditions,
    v.allergies,
    v.state,
    v.district,
    v.city,
    v.area,
    s.latitude,
    s.longitude,
    s.status,
    s.trigger_source,
    s.severity,
    s.category,
    s.notes,
    s.scanned_at,
    s.acknowledged_at,
    vc.caretaker_id,
    CONCAT(c.first_name, ' ', c.last_name) AS caretaker_name,
    c.email AS caretaker_email,
    c.mobile AS caretaker_mobile
FROM sos_logs s
JOIN users u ON s.veteran_id = u.user_id
LEFT JOIN veteran_details v ON u.user_id = v.user_id
LEFT JOIN veteran_caretakers vc ON vc.veteran_id = u.user_id AND vc.is_active = TRUE AND vc.is_primary = TRUE
LEFT JOIN users c ON vc.caretaker_id = c.user_id
WHERE s.status IN ('active', 'acknowledged');
