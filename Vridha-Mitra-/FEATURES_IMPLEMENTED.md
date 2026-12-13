# Features Implemented

## 1. Role-Aware Authentication & Persistent Sessions
- **Password Hashing**: PBKDF2-HMAC-SHA256 with 16-byte CSPRNG salt and 15,000 iterations (`backend/src/crypto.cpp`), plus transparent upgrade of legacy plaintext passwords on login.
- **Session Lifecycle**: Short-lived signed access tokens (`15 min`) + rotating 7-day refresh tokens persisted in `user_sessions` (`POST /api/login`, `POST /api/auth/refresh`, `POST /api/auth/logout`, `GET /api/auth/me`).
- **Frontend Persistence (`config.js`)**: `VridhaAuth.apiFetch()` automatically refreshes expired access tokens on `401` and keeps users signed in across page refreshes and browser restarts until logout or expiry.
- **Role-Based Access Control**: Enforced on backend APIs for `veteran`, `caretaker`, and `admin` roles.

## 2. Person-Specific NFC & QR Identification
- **One Record Per Veteran (`veteran_identifications`)**:
  - Unique `nfc_tag_uid` enforcement (`409 Conflict` if an active NFC tag is already assigned to another veteran).
  - Activate / deactivate / replace NFC tags (`POST /api/identification/nfc/assign`, `POST /api/identification/nfc/status`).
  - Web NFC (`NDEFReader`) read/write support on compatible mobile browsers + automatic QR code fallback on desktop/unsupported browsers.
  - Secure 256-bit random QR token generation (`POST /api/identification/qr/generate`) stored as `SHA-256` hash for lookup and encrypted blob for authorized display (`GET /api/identification/status`).
  - Instant revocation (`POST /api/identification/qr/revoke`) and regeneration.
  - Frontend **View**, **Download PNG**, and **Print ID Card** displaying Veteran Name and ID beside the QR code.
- **Public Emergency Scan (`scan.html`, `/emergency/identify/<TOKEN>`)**:
  - Works **without login** for emergency responders.
  - Rate-limited (`429 Too Many Requests` above 30 req/min/IP).
  - Exposes only minimum permitted emergency info (name, age, blood group, medical conditions, allergies, emergency contact, city/area, primary caretaker name). Never exposes Aadhaar, password, or private user tables.

## 3. Automatic Caretaker Notification System
- **Caretaker Assignment (`veteran_caretakers`)**: Admins or veterans can assign/reassign primary caretakers (`POST /api/caretakers/assign`).
- **Targeted Dispatch**: When SOS is triggered (`POST /api/emergency/sos` or `/api/nfc/sos`), notifications and persistent `notification_jobs` are created **only for assigned active caretakers** (plus admins when `NOTIFY_ADMINS_ON_SOS=true`).
- **Emergency Lifecycle**: `active` → `acknowledged` (`POST /api/emergency/acknowledge`) → `resolved` (`POST /api/emergency/resolve`).
- **Persistent Queue Worker (`notification_worker.hpp`)**: Reloads pending/retryable jobs from MySQL on startup into `NotificationJobQueue` and processes them in FIFO order with retry tracking.
- **Dashboard Inbox & Browser Alerts**: Live polling unread badge, read/unread toggle, mark read (`POST /api/notifications/read`), and optional browser Web Notification pop-ups.

## 4. Enhanced Frontend UI/UX
- **Landing Page (`index.html`)**: Live database statistics (`GET /api/public/stats`), direct Emergency Scan link, and session-aware Dashboard button.
- **Elderly-Friendly Dashboard (`dashboard.html`, `dashboard.js`)**: High-contrast buttons, live Leaflet GPS map, search, blood/status filters, Merge Sort controls, Binary Search box, NFC/QR management, notification inbox, emergency history, and live DSA explorer.
- **Veteran Profile (`veteran_profile.html`)**: Full medical/contact/location editor, masked Aadhaar, QR ID preview/download, and personal incident timeline.

## 5. Genuine C++ Data Structures & Algorithms
- Singly Linked List, FIFO Queue, LIFO Stack, N-ary Hierarchy Tree (Preorder/Inorder/Postorder), Weighted Adjacency-List Graph (BFS/DFS/Dijkstra), Merge Sort, and Binary Search integrated into live APIs.
