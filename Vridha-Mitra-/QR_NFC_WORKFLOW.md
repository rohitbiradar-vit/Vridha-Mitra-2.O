# Person-Specific QR Code & NFC Identification Workflow

## 1. One-to-One Veteran Identification Design
In `schema.sql` and `migrations/001_vridhamitra_enhancements.sql`, the `veteran_identifications` table has a `UNIQUE` constraint on `veteran_id`, `nfc_tag_uid`, `nfc_token_hash`, and `qr_token_hash`.

This guarantees:
- **Veteran A (ID 101)** gets **NFC Tag A** (`NFC-TAG-A-101`) + **QR Code A** (`qr_token_hash` of `TOKEN_A`) + **Caretaker X**.
- **Veteran B (ID 102)** gets **NFC Tag B** (`NFC-TAG-B-102`) + **QR Code B** (`qr_token_hash` of `TOKEN_B`) + **Caretaker Y**.
- Attempting to assign an active NFC Tag UID (`NFC-TAG-A-101`) to Veteran B fails with **`409 Conflict`**.

## 2. Assignment & QR Generation Flow
1. An authorized user (`admin`, assigned `caretaker`, or the `veteran` themselves) opens **NFC & QR ID Cards** in `dashboard.html`.
2. **NFC Assignment (`POST /api/identification/nfc/assign`)**:
   - Can read a physical card UID using **Web NFC (`NDEFReader`)** on Chrome for Android, or accept a hardware UID manually on desktop/iOS.
   - Checks uniqueness in MySQL and activates `nfc_status = 'active'`.
   - Automatically generates a corresponding QR token if none is active yet.
3. **QR Generation (`POST /api/identification/qr/generate`)**:
   - Backend generates 32 cryptographically random bytes (`256 bits` via Win32 `CryptGenRandom` / `/dev/urandom`) encoded as a 43-character URL-safe opaque token.
   - Stores **only** `SHA-256(token)` in `qr_token_hash` (for validation) and an HMAC-authenticated encrypted copy in `qr_token_cipher` (so authorized users can re-display, download as PNG, or print the card without invalidating it).
   - **Never** puts Aadhaar, password, blood group, or mobile numbers inside the QR URL.
   - QR URL format: `http://<host>:8080/emergency/identify/<OPAQUE_TOKEN>`.

## 3. Emergency Scan & Caretaker Notification Flow
```text
Bystander scans QR Code A (or taps NFC Tag A)
        │
        ▼
Opens /emergency/identify/<TOKEN_A>  (scan.html — NO login required)
        │
        ├──► GET /api/emergency/identify/<TOKEN_A>  (Rate-limited: 30 req/60s)
        │      1. Backend hashes TOKEN_A -> SHA-256(TOKEN_A)
        │      2. Looks up veteran_identifications WHERE qr_token_hash = ? AND qr_status = 'active'
        │      3. Returns ONLY permitted emergency details:
        │         Full Name, Age, Blood Group, Conditions, Allergies,
        │         Emergency Contact, City/Area, Primary Caretaker Name
        │
        └──► Bystander taps "SEND EMERGENCY SOS" -> POST /api/emergency/sos
               1. Backend validates TOKEN_A -> resolves Veteran A
               2. Inserts active event in sos_logs (with GPS lat/lng & source='qr'/'nfc')
               3. Queries veteran_caretakers -> finds ONLY Caretaker X
               4. Inserts notification + notification_job in MySQL inside transaction
               5. Enqueues job in C++ FIFO NotificationJobQueue -> processes immediately
               6. Caretaker X sees red alert & map pin on dashboard.html + Notification Inbox
```

## 4. Revocation & Deactivation
- **Revoke QR (`POST /api/identification/qr/revoke`)**: Sets `qr_status = 'revoked'` and clears `qr_token_hash` / `qr_token_cipher`. Any future scan of the old QR code returns `404`.
- **Deactivate NFC (`POST /api/identification/nfc/status`)**: Sets `nfc_status = 'deactivated'`, immediately blocking scans of that card until reactivated.
- **Browser Compatibility**: If Web NFC is unavailable (desktop browsers, iOS Safari), the UI automatically informs the user and defaults to the universal QR Code scan/print/download workflow.
