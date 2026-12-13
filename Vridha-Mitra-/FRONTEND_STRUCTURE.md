# VridhaMitra — Frontend Structure (Phase 1)

## 1. Design System & Libraries
- **Framework**: Bootstrap 5.3.3 (CDN)
- **Icons**: Font Awesome 6.6.0 (CDN)
- **Typography**: Google Fonts (`Poppins`)
- **Charts**: Chart.js 4.4.3 (CDN)
- **Maps**: Google Maps JavaScript API (dynamically loaded when `GOOGLE_MAPS_API_KEY` is configured in `.env`)
- **Theme**: Clinical Navy (`#0f2942`), Medical Teal (`#0d9488`), Warm Amber (`#f59e0b`), Off-White Canvas (`#f3f6fb`), accessible contrast and responsive mobile drawer navigation.

---

## 2. Pages & Scripts

| File | Role |
| :--- | :--- |
| `index.html` | Public healthcare landing page displaying live non-sensitive file counts (`/api/public/stats`), Phase 1 summary, and planned future scope |
| `login.html` + `auth.js` | Admin login portal with automatic First-Time Setup flow (`/api/auth/setup`) when `data/admin.txt` has no administrator |
| `dashboard.html` + `dashboard.css` + `dashboard.js` | Central Admin Console with 6 interactive sections (Overview & Charts, Register Veteran, Veterans Directory, Family Contacts, Google Maps View, Admin & Settings) |
| `veteran_profile.html` | Dedicated detailed profile view showing personal, medical, location, and linked family contacts for a veteran |
| `about.html` | Complete About VridhaMitra page covering problem statement, platform impact, Phase 1 stack, and roadmap |
| `workflow.html` | Interactive 9-step Workflow visualizer clearly distinguishing Phase 1 implemented steps (1–3) vs Planned Future Phase steps (4–9) |
| `register.html` | Redirect/info bridge guiding users to the Admin Console's multi-section Veteran Registration form |
| `config.js` | Global `API_BASE_URL`, `VridhaAuth` token/session manager, `showToast`, and `escapeHtml` XSS helper |

---

## 3. Dashboard Sections
1. **Overview & Analytics**: Live KPI cards + 5 Chart.js visualizations (Registrations Over Time, Blood Group Distribution, Age Groups, Family Contact Coverage, Emergency History Summary with clean empty states) + Recent Activity timeline.
2. **Register Veteran**: Multi-section form (Personal, Medical, Dynamic Multiple Family Contacts, Location + GPS Geolocation button).
3. **Veterans Directory**: Live search, Blood/Status filters, Merge Sort controls, C++ Binary Search by ID, Edit modal, Delete confirmation modal, and Profile link.
4. **Family Contacts**: Filterable contact directory with Add/Delete modal.
5. **Google Maps View**: Interactive Google Maps view with veteran markers, InfoWindows, zoom/pan, geolocation centering, veteran selector, missing-coordinates list, and clear API-key setup guidance when unconfigured.
6. **Admin & Settings**: Admin profile editor, `application_settings.txt` editor, `data/*.txt` storage diagnostics, and `emergency_history.txt` viewer.
