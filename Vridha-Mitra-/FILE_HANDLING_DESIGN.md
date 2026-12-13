# VridhaMitra — File Handling Design (Phase 1)

## 1. Storage Directory & Files
All application data is stored inside the `data/` directory (configurable via `DATA_DIR` in `.env`). `HttpServer::serveStaticPath` explicitly blocks HTTP access to `/data/` so raw files cannot be downloaded by clients.

| File | Purpose | Write Pattern |
| :--- | :--- | :--- |
| `data/veterans.txt` | Registered veteran personal, medical, and location records | `ios::app` on create; atomic `.tmp` replacement on update/delete |
| `data/family_members.txt` | Family contacts linked to `veteran_id` and `veteran_code` | `ios::app` on create; atomic `.tmp` replacement on update/delete |
| `data/admin.txt` | Admin accounts with PBKDF2-HMAC-SHA256 password hashes | `ios::app` on setup/create; atomic `.tmp` replacement on login/update |
| `data/emergency_history.txt` | Optional historical emergency records (read-only in Phase 1) | `ios::in` read with graceful empty state if 0 records |
| `data/application_settings.txt` | Key-value application & map defaults | `ios::out` / atomic `.tmp` replacement |
| `data/activity_log.txt` | Real timestamped audit events (registrations, updates, deletions, family additions) | `ios::app` append |

---

## 2. Record Format & Escaping
Records are stored one per line using a pipe-delimited (`|`) format with a leading `#` schema comment header:

- **`veterans.txt`** (22 fields):
  `id|veteran_code|full_name|dob|age|gender|mobile|email|blood_group|allergies|medical_conditions|medical_instructions|address|city|state|postal_code|has_coords|lat|lng|is_active|created_at|updated_at`
- **`family_members.txt`** (10 fields):
  `id|veteran_id|veteran_code|full_name|relationship|mobile|email|is_primary|created_at|updated_at`
- **`admin.txt`** (9 fields):
  `id|username|full_name|email|mobile|password_hash|designation|created_at|last_login_at`

To prevent user-entered `|`, `\`, or newlines from breaking record parsing, `FileManager::escapeField` and `FileManager::unescapeField` encode `\` -> `\\`, `|` -> `\p`, `\n` -> `\n`, and `\r` -> `\r`.

---

## 3. Safe File Handling Guarantees
1. **C++ Streams Used**: `std::ifstream` (`std::ios::in`), `std::ofstream` (`std::ios::out | std::ios::trunc`), and `std::fstream` (`std::ios::out | std::ios::app`).
2. **Atomic Temporary-File Replacement**: Updates and deletions write all records into `<filename>.tmp`, flush and verify stream state, and atomically replace the original file (`MoveFileExA` with `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH` on Windows, `std::rename` on POSIX).
3. **Missing & Empty Files**: `initializeStorage()` creates `data/` and initializes header lines if files are missing; `load*()` methods return empty vectors cleanly without crashing if files do not exist.
4. **Invalid Records**: Lines with insufficient columns or invalid numeric IDs are skipped safely and counted in `FileStorageDiagnostics` (`invalid_veteran_lines`, `invalid_family_lines`, etc.).
5. **Thread Safety**: All `FileManager` operations acquire `PlatformMutex` via `LockGuard` so concurrent HTTP requests never interleave writes.
