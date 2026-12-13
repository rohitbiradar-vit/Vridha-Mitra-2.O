# VridhaMitra — Phase 2 Testing Report

## 1. Automated C++ Integration & Security Test Suite
- **Test Runner**: `backend/tests/test_server.cpp` via `.\build.ps1 -Test` (`g++ 6.3.0`, C++14, `-Wall -Wextra`, zero MySQL).
- **Result**: **PASSED** (`ALL PHASE 1 & PHASE 2 TESTS PASSED SUCCESSFULLY!`).

### Phase 2 Test Matrix
| # | Scenario | Verification | Result |
| :--- | :--- | :--- | :--- |
| 1 | Register veteran + auto token generation | `POST /api/veterans` returned `201` with `emergency_link.status == "active"` and 32-char CSPRNG URL | **PASS** |
| 2 | Unique emergency URL per veteran | Registered Veteran 1 and Veteran 2; verified distinct tokens (`vet1Token != vet2Token`) | **PASS** |
| 3 | No plaintext tokens on disk | Inspected `data_test_phase1/emergency_tokens.txt` and confirmed raw token string does not appear | **PASS** |
| 4 | Public emergency HTML & JSON routes | `GET /emergency/{token}` returned `200` (`emergency_profile.html`); `GET /api/emergency/{token}` returned minimum approved profile | **PASS** |
| 5 | Privacy field filtering | Verified `email`, `address`, and `latitude`/`longitude` are omitted from `/api/emergency/{token}` | **PASS** |
| 6 | Invalid token handling | `GET /api/emergency/nonexistent-token-1234567890` returned `404` (`TOKEN_INVALID`) | **PASS** |
| 7 | Token regeneration | `POST /api/veterans/{id}/regenerate-emergency-link` revoked old token (`410 TOKEN_REVOKED`) and activated new token (`200`) | **PASS** |
| 8 | Token revocation | `POST /api/veterans/{id}/revoke-emergency-link` returned `200` and subsequent scan returned `410 TOKEN_REVOKED` | **PASS** |
| 9 | Consent enforcement | Updating `emergency_consent: false` caused `/api/emergency/{token}` to return `403 CONSENT_DISABLED` | **PASS** |
| 10 | Restart persistence | Stopped server instance #1, restarted instance #2 on same directory, verified `GET /api/veterans/{id}/emergency-link` and public profile persisted | **PASS** |
| 11 | Profile update reflection | Updated Veteran 2 (`city: "Nashik"`, `blood_group: "A+"`), verified public emergency endpoint reflected updated values immediately | **PASS** |
| 12 | Rate limiting & admin auth | Verified unauthenticated `/api/veterans/{id}/emergency-link` returns `401`, and >30 requests/min on `/api/emergency/*` returns `429 RATE_LIMITED` | **PASS** |
| 13 | Phase 1 regression checks | Verified file-handling diagnostics, Binary Search, stats, charts, Google Maps locations, and cascade deletion | **PASS** |

---

## 2. Live Server Restart Persistence Check (`vridhamitra_server.exe`)
Executed against `vridhamitra_server.exe` on port `18085`:
- Registered admin and veteran `VM-0001` (`Mohan Rao`), generating `http://127.0.0.1:18085/emergency/FBJorB5Z33sIEJXqnq8b_zjvf5XccmPB`.
- Terminated and restarted `vridhamitra_server.exe` against the same `data_live_verify/` directory.
- Verified `GET /emergency/FBJorB5Z33sIEJXqnq8b_zjvf5XccmPB` returned `HTTP 200` and `/api/emergency/FBJorB5Z33sIEJXqnq8b_zjvf5XccmPB` returned the persisted veteran & family contact payload.

---

## 3. Phone Camera & Deployment Notes
- Real-device smartphone QR scanning outside the development PC requires either:
  1. Accessing the dashboard over your local Wi-Fi using your PC's LAN IP (`http://<LAN-IP>:8080/dashboard.html`) so the generated QR encodes the reachable LAN IP, **or**
  2. Deploying behind HTTPS with `PUBLIC_BASE_URL=https://your-domain.com` in `.env`.
- `localhost` / `127.0.0.1` URLs work on the local machine only and cannot be resolved by an external phone camera.
