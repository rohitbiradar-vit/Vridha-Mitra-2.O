# Setup and Run Guide (Phase 1 — Zero MySQL)

## 1. Prerequisites
- **No MySQL server or connector required.** All persistence uses C++14 OOP file handling in `data/`.
- **C++14 Compiler**:
  - **Windows**: MinGW `g++` (GCC 6.3.0+ tested), MinGW-w64, or MSVC (Visual Studio Build Tools).
  - **Linux (Ubuntu/Debian)**: `sudo apt install -y g++ cmake make`
  - **macOS**: `xcode-select --install` and optionally `brew install cmake`

---

## 2. Configuration (`.env`)
Review `.env` (copied from `.env.example` if needed):
```env
HOST=0.0.0.0
PORT=8080
DATA_DIR=data
SESSION_SECRET=vridhamitra-phase1-local-secret-change-in-prod
GOOGLE_MAPS_API_KEY=
```
- Set `GOOGLE_MAPS_API_KEY` if you want live Google Maps tiles (see `GOOGLE_MAPS_SETUP.md`).

---

## 3. Build, Test & Run Commands

### Windows PowerShell (Recommended)
```powershell
cd C:\Users\ADMIN\Downloads\vridha_mitra2\Vridha-Mitra-

# Run automated Phase 1 C++ OOP & file-handling integration tests
.\build.ps1 -Test

# Compile and start the backend server
.\build.ps1 -Run
```

### Makefile (Windows MinGW / Linux / macOS)
```bash
mingw32-make test   # On Linux/macOS: make test
mingw32-make run    # On Linux/macOS: make run
```

### CMake (Cross-Platform)
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

---

## 4. Accessing the Application
Once `[READY] Listening on http://0.0.0.0:8080` appears:
- Landing Page: `http://localhost:8080/index.html`
- Admin Login / Initial Setup: `http://localhost:8080/login.html`
- Dashboard: `http://localhost:8080/dashboard.html`
- About VridhaMitra: `http://localhost:8080/about.html`
- Interactive Workflow: `http://localhost:8080/workflow.html`

> **First-Time Login:** On a clean installation (`data/admin.txt` has no admins yet), `login.html` automatically shows the **Initial Admin Setup** form so you can create your first password-hashed admin account securely.
