# VridhaMitra — API Documentation (Phase 1 & Phase 2)

Base URL: `http://localhost:8080/api` (or `https://your-domain.com/api` in deployment)  
Admin endpoints require `Authorization: Bearer <access_token>`.  
Storage: C++14 OOP File Handling (`data/*.txt`) — **No MySQL required**.

---

## 1. Public Health, Config & Aggregate Stats
- `GET /api/health` — Returns backend status, storage diagnostics status, and `"mysql_required": false`.
- `GET /api/public/config` — Returns `app_name`, `phase`, `google_maps_configured`, `google_maps_api_key` (if set in `.env`), and default map center/zoom.
- `GET /api/public/stats` — Returns non-sensitive counts (`total_veterans`, `total_family_members`, `active_veterans`, `emergency_history_count`).

---

## 2. Admin Authentication & Settings
- `GET /api/auth/setup-status` — Checks whether `data/admin.txt` has an initial admin (`needs_setup`).
- `POST /api/auth/setup` — Creates the initial PBKDF2-HMAC-SHA256 admin when none exists (`403` once an admin exists).
- `POST /api/login` (`POST /api/admin/login`) — Authenticates admin and returns `access_token` + `user`.
- `POST /api/auth/logout` — Revokes active session token.
- `GET /api/auth/me` — Returns authenticated admin details.
- `GET /api/admin/profile` & `PUT /api/admin/profile` — View/update admin profile and `data/*.txt` diagnostics.
- `GET /api/settings` & `PUT /api/settings` — Read/update `data/application_settings.txt`.

---

## 3. Veterans & Family Management (Admin Bearer Auth Required)
- `POST /api/veterans` — Registers a veteran (validates fields, prevents duplicate ID/email, links optional `family_members[]`) and **automatically generates a unique emergency token & URL** returned in `emergency_link`.
- `GET /api/veterans` — Filter (`?search=&blood_group=&status=`) and sort (`?sort_by=id|name|age&order=asc|desc`) via C++ Merge Sort $O(n \log n)$.
- `GET /api/veterans/search?veteran_id=<id>` — C++ Binary Search $O(\log n)$ by numeric ID or code lookup.
- `GET /api/veterans/profile?id=<id_or_code>` — Full veteran profile + associated family members.
- `PUT /api/veterans/update` — Updates veteran record (including `emergency_consent`) atomically via `.tmp` replacement.
- `DELETE /api/veterans/delete?id=<id>` (or `DELETE /api/veterans/{id}`) — Deletes veteran, linked family members, and linked emergency tokens atomically.
- `GET /api/family`, `POST /api/family`, `PUT /api/family/update`, `DELETE /api/family/delete?id=<id>` — Manage family contacts linked by `veteran_id`.

---

## 4. Dashboard Analytics & Google Maps (Admin Bearer Auth Required)
- `GET /api/dashboard/stats` — Live overview counts from `data/*.txt`.
- `GET /api/dashboard/charts` — Real Chart.js datasets (registrations over time, blood groups, age groups, family coverage, emergency summary if data exists).
- `GET /api/dashboard/activity?limit=15` — Timestamped recent system activity.
- `GET /api/locations` — Veteran location markers & missing-coordinate flags for Google Maps.

---

## 5. Phase 2 Emergency URL & QR Link Management (Admin Bearer Auth Required)
- `GET /api/veterans/{id}/emergency-link`
  - Returns `{ veteran_id, veteran_code, status, emergency_url, created_at, revoked_at, has_active_token, is_localhost_base }`.
- `POST /api/veterans/{id}/regenerate-emergency-link`
  - Atomically revokes previous active token and generates a new 192-bit CSPRNG token & URL.
- `POST /api/veterans/{id}/revoke-emergency-link`
  - Revokes active token immediately (`status: "revoked"`).

---

## 6. Public Emergency Profile Routes (No Login Required, Rate-Limited: 30 req/60s/IP)
- `GET /emergency/{token}`
  - Serves `emergency_profile.html` directly for QR code scans.
- `GET /api/emergency/{token}`
  - **200 OK**: `{ "success": true, "emergency_profile": { veteran_code, full_name, age, gender, blood_group, allergies, medical_conditions, medical_instructions, city, state, last_updated, family_contacts: [{ full_name, relationship, mobile, is_primary }] } }`
  - **400 Bad Request**: `TOKEN_MALFORMED`
  - **403 Forbidden**: `CONSENT_DISABLED`
  - **404 Not Found**: `TOKEN_INVALID`
  - **410 Gone**: `TOKEN_REVOKED`
  - **429 Too Many Requests**: `RATE_LIMITED`
