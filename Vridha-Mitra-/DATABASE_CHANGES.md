# Database Changes & Schema Guide

Migration File: `migrations/001_vridhamitra_enhancements.sql`  
Fresh-Install Schema: `schema.sql`

## 1. Existing Tables Preserved & Extended
No existing tables or data are deleted. `001_vridhamitra_enhancements.sql` uses an idempotent MySQL 8.0 helper procedure (`vridha_add_col_if_missing`) and `CREATE TABLE IF NOT EXISTS` so it can be applied safely on an existing database.

### `users` (Unchanged columns, upgraded password storage)
- Stores `user_id` (PK), `first_name`, `last_name`, `email` (UNIQUE), `mobile`, `password` (now stores `$pbkdf2-sha256$...` hashes), `role` (`veteran`, `caretaker`, `admin`), `created_at`.

### `veteran_details` (Extended)
- Existing columns: `detail_id` (PK), `user_id` (UNIQUE FK -> `users.user_id` `ON DELETE CASCADE`), `age`, `gender`, `blood_group`, `emergency_contact`, `aadhaar_number`.
- Added columns:
  - `medical_conditions TEXT NULL`
  - `allergies VARCHAR(255) NULL`
  - `state VARCHAR(80) NULL DEFAULT 'Maharashtra'`
  - `district VARCHAR(80) NULL DEFAULT 'Pune'`
  - `city VARCHAR(80) NULL DEFAULT 'Pune'`
  - `area VARCHAR(100) NULL DEFAULT 'Camp'`

### `sos_logs` (Extended for Emergency Lifecycle)
- Modified `status`: `ENUM('active', 'acknowledged', 'resolved') NOT NULL DEFAULT 'active'`
- Added columns:
  - `trigger_source ENUM('manual', 'nfc', 'qr') NOT NULL DEFAULT 'manual'`
  - `severity ENUM('critical', 'high', 'medium') NOT NULL DEFAULT 'high'`
  - `category VARCHAR(80) NOT NULL DEFAULT 'Medical Emergency'`
  - `notes VARCHAR(255) NULL`
  - `acknowledged_by INT NULL`, `acknowledged_at TIMESTAMP NULL`
  - `resolved_by INT NULL`, `resolved_at TIMESTAMP NULL`

## 2. New Tables Added

### `user_sessions`
Stores persistent refresh sessions for token rotation and immediate revocation on logout.
- `session_id CHAR(36) PRIMARY KEY`
- `user_id INT NOT NULL` (FK -> `users.user_id` `ON DELETE CASCADE`)
- `refresh_token_hash CHAR(64) NOT NULL UNIQUE`
- `user_agent VARCHAR(255) NULL`
- `expires_at TIMESTAMP NOT NULL`, `revoked BOOLEAN NOT NULL DEFAULT FALSE`
- Index: `idx_session_user_active (user_id, revoked, expires_at)`

### `veteran_caretakers`
Maps veterans to assigned caretakers.
- `assignment_id INT AUTO_INCREMENT PRIMARY KEY`
- `veteran_id INT NOT NULL`, `caretaker_id INT NOT NULL`, `assigned_by INT NULL`
- `relationship VARCHAR(80)`, `is_primary BOOLEAN`, `is_active BOOLEAN`, `assigned_at TIMESTAMP`
- `UNIQUE KEY uq_vet_caretaker (veteran_id, caretaker_id)`
- Indexes: `idx_vc_caretaker_active`, `idx_vc_veteran_active`

### `veteran_identifications`
Enforces one identification record per veteran linking their NFC tag and QR code.
- `ident_id INT AUTO_INCREMENT PRIMARY KEY`
- `veteran_id INT NOT NULL UNIQUE` (FK -> `users.user_id` `ON DELETE CASCADE`)
- `nfc_tag_uid VARCHAR(128) NULL UNIQUE`, `nfc_token_hash CHAR(64) NULL UNIQUE`, `nfc_status ENUM('unassigned', 'active', 'deactivated')`
- `qr_token_hash CHAR(64) NULL UNIQUE`, `qr_token_cipher VARCHAR(512) NULL`, `qr_token_prefix VARCHAR(16) NULL`, `qr_status ENUM('unassigned', 'active', 'revoked')`

### `notifications`
Stores caretaker and admin emergency notifications.
- `notification_id INT AUTO_INCREMENT PRIMARY KEY`
- `event_id` (FK -> `sos_logs.log_id`), `recipient_user_id` (FK -> `users.user_id`), `veteran_id` (FK -> `users.user_id`)
- `title`, `message`, `channel ENUM('dashboard','webhook','email')`, `is_read`, `read_at`, `acknowledged_at`, `created_at`
- Index: `idx_notif_recipient_unread (recipient_user_id, is_read, created_at)`

### `notification_jobs`
Persists queued notification jobs so pending/retryable jobs survive server restarts.
- `job_id INT AUTO_INCREMENT PRIMARY KEY`
- `notification_id` (FK -> `notifications`), `event_id` (FK -> `sos_logs`), `recipient_user_id` (FK -> `users`)
- `channel`, `payload_json`, `status ENUM('pending','processing','sent','failed')`, `attempts`, `max_attempts`, `last_error`, `next_retry_at`, `processed_at`
- Index: `idx_jobs_pending (status, next_retry_at, job_id)`

## 3. Updated View: `active_emergency_dispatch`
Joins `sos_logs`, `users`, `veteran_details`, primary `veteran_caretakers`, and caretaker `users` for `WHERE s.status IN ('active', 'acknowledged')`.
