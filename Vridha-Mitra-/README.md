# VridhaMitra — Smart Emergency Assistance System (C++ & MySQL Backend)

VridhaMitra is a DBMS course project providing NFC-based emergency SOS dispatch, live GPS tracking, and veteran medical profile management. The backend has been refactored from Python/FastAPI to a high-performance, multi-threaded **C++14** server using native OS sockets (Winsock2 / POSIX) and the official **MySQL C Client API (`libmysql` / `libmysqlclient`)** with prepared statements and ACID transactions.

---

## Project Architecture

```text
Vridha-Mitra-/
├── backend/
│   ├── include/
│   │   ├── json.hpp           # RFC 8259 JSON parser & serializer (zero external deps)
│   │   ├── http_server.hpp    # Multi-threaded HTTP/1.1 + CORS + static file server
│   │   ├── database.hpp       # IDatabase interface & MySQL C API prepared-statement driver
│   │   └── api_routes.hpp     # REST API route handlers (/api/*)
│   ├── src/
│   │   └── main.cpp           # Server entry point & .env configuration loader
│   └── tests/
│       └── test_server.cpp    # Live TCP HTTP end-to-end integration test suite
├── schema.sql                 # MySQL database, tables, and active_emergency_dispatch view
├── CMakeLists.txt             # Cross-platform CMake build configuration
├── Makefile                   # Cross-platform Make build file (Linux / macOS / MinGW-w64)
├── build.ps1                  # Windows PowerShell build & run script
├── .env.example               # Sample database & server environment variables
├── config.js                  # Dynamic API_BASE_URL configuration (port 8080)
├── auth.js                    # Frontend registration & login integration
├── index.html                 # Landing page
├── login.html / register.html # Auth pages
├── dashboard.html             # Live Leaflet tracking & incident feed
├── scan.html                  # NFC/QR GPS emergency scanner
└── nfc_profile.html           # Emergency profile & rescue resolution page
```

---

## API Endpoints

| Method | Endpoint | Description |
| :--- | :--- | :--- |
| `GET` | `/api/health` | Health check (`{"status":"ok"}`) |
| `POST` | `/api/register` | Registers a user in `users` (and `veteran_details` when `role == "veteran"`) inside a MySQL transaction |
| `POST` | `/api/login` | Authenticates credentials against `users` and returns profile details (`401` on failure) |
| `POST` | `/api/nfc/sos` | Resolves prior active alerts and inserts a new active GPS SOS row in `sos_logs` inside a transaction (`404` if veteran not found) |
| `GET` | `/api/dashboard/status?email=...` | Queries `active_emergency_dispatch` joined with `users` for the latest active alert |
| `POST` | `/api/nfc/resolve` | Marks active SOS logs for the veteran as `'resolved'` |
| `OPTIONS` | `*` | Automatic CORS preflight support (`204 No Content`) |

The C++ server also serves the frontend HTML/CSS/JS/image files directly from the repository root (e.g., `http://localhost:8080/index.html`).

---

## 1. Database Setup (MySQL 8.0+)

1. Ensure MySQL Server is running.
2. Create the database, tables, and view using `schema.sql`:
   ```bash
   mysql -u root -p < schema.sql
   ```
3. Copy `.env.example` to `.env` and update your MySQL credentials if needed:
   ```env
   DB_HOST=localhost
   DB_PORT=3306
   DB_USER=root
   DB_PASSWORD=root123
   DB_NAME=vridhamitra
   HOST=0.0.0.0
   PORT=8080
   ```
   *(Real environment variables override `.env`; if `.env` is omitted, defaults match the original configuration above.)*

---

## 2. Build & Run Instructions

### Prerequisites
- **Windows (32-bit MinGW GCC 6.3.0+ OR 64-bit MinGW-w64 / MSVC)** + **MySQL Server 8.0+**:
  - **MinGW GCC 6.3.0 (`mingw32`, C++14)** works out of the box — `build.ps1`, `Makefile`, and `CMakeLists.txt` automatically enable the MySQL 8.0 CLI Bridge (`-DVRIDHAMITRA_MYSQL_CLI`) to talk directly to 64-bit `C:\Program Files\MySQL\MySQL Server 8.0\bin\mysql.exe` without needing a 64-bit compiler.
  - **64-bit MinGW-w64 (`x86_64`) or MSVC (`x64`)** automatically links directly against `C:\Program Files\MySQL\MySQL Server 8.0\lib\libmysql.lib` using native `MYSQL_STMT` prepared statements.
- **Linux (Ubuntu/Debian)**:
  ```bash
  sudo apt update && sudo apt install -y g++ cmake make libmysqlclient-dev
  ```
- **macOS (Homebrew)**:
  ```bash
  brew install cmake mysql-client
  ```

### Option A: Windows PowerShell Script (`build.ps1`)
```powershell
# Build and immediately run the C++ server
.\build.ps1 -Run

# Or run the live HTTP integration test suite (no live MySQL required)
.\build.ps1 -Test
```

### Option B: CMake (Windows, Linux, macOS)
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Run integration tests
ctest --test-dir build --output-on-failure

# Run the backend server (Windows: .\build\Release\vridhamitra_server.exe or .\build\vridhamitra_server.exe)
./build/vridhamitra_server
```
*(If MySQL is in a custom path, pass `-DMYSQL_DIR="C:/Program Files/MySQL/MySQL Server 8.0"` to `cmake`.)*

### Option C: Makefile (Linux, macOS, Windows MinGW-w64)
```bash
make          # Compiles vridhamitra_server
make test     # Compiles and runs all 13 HTTP integration tests
make run      # Starts the backend server on port 8080
make clean    # Removes compiled binaries
```

---

## 3. Using the Frontend

Once `vridhamitra_server` is running on port `8080`:
- Open `http://localhost:8080/index.html` (or `login.html`, `register.html`, `dashboard.html`) in your browser.
- For NFC phone scans on the same Wi-Fi/LAN, open `http://<YOUR-PC-LAN-IP>:8080/scan.html?user=<veteran-email>` or `nfc_profile.html?user=<veteran-email>`.
- `config.js` automatically resolves `API_BASE_URL` to port `8080` on the current host (and falls back to `http://localhost:8080/api` when opened via `file://`).
