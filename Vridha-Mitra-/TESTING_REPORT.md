# VridhaMitra — Phase 1 Testing Report

## 1. Automated C++ Integration & File-Handling Test Suite
- **Test Runner**: `backend/tests/test_server.cpp` compiled via `.\build.ps1 -Test` (`g++ 6.3.0`, C++14, `-Wall -Wextra`, zero MySQL libraries).
- **Result**: **PASSED** (`ALL PHASE 1 OOP, FILE-HANDLING, PERSISTENCE & API TESTS PASSED!`).

### Verified Test Cases
| # | Test Scenario | Verification Method | Result |
| :--- | :--- | :--- | :--- |
| 1 | Missing & invalid file handling | `FileManager::loadVeterans` tested on missing file and malformed lines | **PASS** (skipped 2 invalid lines safely without crash) |
| 2 | Confirm no MySQL required | Built `vridhamitra_server.exe` and `vridhamitra_tests.exe` with no MySQL headers/libs; `GET /api/health` returned `mysql_required: false` | **PASS** |
| 3 | Secure Admin Setup & PBKDF2 hashing | `POST /api/auth/setup`, inspected `data/admin.txt` for `$pbkdf2-sha256$` and absence of plaintext password | **PASS** |
| 4 | Register new veteran & prevent duplicate IDs | `POST /api/veterans` returned `201` (`VM-0001`); duplicate `VM-0001` returned `409 Conflict` | **PASS** |
| 5 | Register multiple family members | 2 family members attached on registration + 1 added via `POST /api/family` linked to veteran ID | **PASS** |
| 6 | Server restart persistence | Stopped server instance #1, started fresh server instance #2 against same data directory, verified `GET /api/veterans` returned 2 records | **PASS** |
| 7 | Search using Veteran ID (Binary Search) | `GET /api/veterans/search?veteran_id=1` ran Merge Sort + Binary Search $O(\log n)$ | **PASS** |
| 8 | Retrieve full veteran profile | `GET /api/veterans/profile?id=VM-0001` returned veteran + 2 linked family members | **PASS** |
| 9 | Update veteran information safely | `PUT /api/veterans/update` updated city and blood group via atomic `.tmp` replacement | **PASS** |
| 10 | Delete test veteran & cascade cleanup | `DELETE /api/veterans/delete?id=1` removed veteran + 2 linked family contacts | **PASS** |
| 11 | Dashboard statistics & Chart.js data | `GET /api/dashboard/stats` & `GET /api/dashboard/charts` verified live file counts and `has_emergency_data: false` when empty | **PASS** |
| 12 | Google Maps config & location markers | `GET /api/public/config` verified missing-key reporting; `GET /api/locations` returned `total_veterans=2`, `with_coordinates=1` | **PASS** |
| 13 | Static frontend serving & `/data/` protection | `GET /index.html` returned `200`; `GET /data/admin.txt` returned `404` | **PASS** |

---

## 2. Live Server Smoke Verification (`vridhamitra_server.exe`)
Executed live against `vridhamitra_server.exe` listening on port `18080`:
- Verified storage initialization created `veterans.txt`, `family_members.txt`, `admin.txt`, `emergency_history.txt`, `application_settings.txt`, and `activity_log.txt`.
- Verified HTTP `200` static responses for `index.html`, `login.html`, `dashboard.html`, `about.html`, `workflow.html`, `veteran_profile.html`, and `register.html`.
- Verified `/api/health` and `/api/public/config` JSON responses.

---

## 3. Notes on Google Maps Live Tile Verification
- Because `GOOGLE_MAPS_API_KEY` is intentionally left blank in `.env` (no key invented), `dashboard.js` renders the **Google Maps API Key Not Configured** setup guide and keeps all saved addresses/coordinates accessible in the Location Directory. Adding a valid key in `.env` activates live Google Maps tiles immediately.
