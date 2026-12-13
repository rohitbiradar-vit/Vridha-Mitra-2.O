# VridhaMitra — Project Architecture (Phase 1)

## 1. High-Level Overview
VridhaMitra Phase 1 is a standalone full-stack application combining a responsive Bootstrap 5 + Chart.js + Google Maps web frontend with a multi-threaded **C++14 OOP** HTTP/1.1 backend and **file-handling persistence** under `data/`. No external database server (such as MySQL) is required.

```text
+------------------------------------------------------------------------+
|                         Web Browser Frontend                           |
|  index.html | login.html | dashboard.html | veteran_profile.html       |
|  about.html | workflow.html | register.html                            |
|  config.js  | auth.js    | dashboard.js   | dashboard.css              |
|  Libraries: Bootstrap 5.3.3, Font Awesome 6.6, Chart.js 4.4,           |
|             Google Maps JavaScript API (when GOOGLE_MAPS_API_KEY set)  |
+-----------------------------------+------------------------------------+
                                    | HTTP/1.1 + JSON (Port 8080)
                                    v
+------------------------------------------------------------------------+
|                  C++14 OOP Backend (vridhamitra_server)                |
|  - HttpServer            (http_server.hpp)                             |
|  - API Routes            (api_routes.hpp)                              |
|  - AuthenticationManager (auth_manager.hpp / .cpp) + crypto.cpp        |
|  - VeteranManager        (veteran_manager.hpp / .cpp) + dsa/algorithms   |
|  - FamilyManager         (family_manager.hpp / .cpp)                   |
|  - DashboardManager      (dashboard_manager.hpp / .cpp)                |
|  - FileManager           (file_manager.hpp / .cpp)                     |
+-----------------------------------+------------------------------------+
                                    | ifstream / ofstream / fstream
                                    | + Atomic Temp-File Replacement
                                    v
+------------------------------------------------------------------------+
|                       File Storage Directory (data/)                   |
|  veterans.txt | family_members.txt | admin.txt                         |
|  emergency_history.txt | application_settings.txt | activity_log.txt   |
+------------------------------------------------------------------------+
```

## 2. Backend Module Responsibilities
- **Domain Entities (`person.hpp`, `veteran.hpp`, `family_member.hpp`, `admin.hpp`)**: Represent real-world actors using inheritance from `Person` and strict encapsulation.
- **`FileManager`**: Centralizes thread-safe (`PlatformMutex`) file I/O, field escaping/unescaping, malformed record skipping, and atomic `.tmp` replacement.
- **`VeteranManager`**: Validates personal/medical/location inputs, auto-calculates age from DOB, prevents duplicate Veteran IDs/emails, executes Merge Sort and Binary Search, and cascades deletes to family contacts.
- **`FamilyManager`**: Links multiple Primary/Secondary family members to valid Veteran IDs.
- **`AuthenticationManager`**: Verifies admin credentials with PBKDF2-HMAC-SHA256 (`crypto.cpp`), issues HMAC-SHA256 Bearer tokens, and manages active sessions.
- **`DashboardManager`**: Computes live KPI statistics, Chart.js series, recent activity timelines, and veteran map locations directly from persisted file records.
