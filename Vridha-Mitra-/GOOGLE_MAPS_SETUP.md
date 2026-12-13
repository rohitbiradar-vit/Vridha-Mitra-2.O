# Google Maps Setup & Integration Guide

## 1. How Google Maps Works in VridhaMitra
VridhaMitra's **Google Maps View** (`dashboard.html` -> **Google Maps View** tab, controlled by `dashboard.js`) uses the **Google Maps JavaScript API** combined with the C++ file-based backend:

1. On dashboard startup, the frontend fetches `GET /api/public/config` to check `google_maps_configured` and `map_default_lat` / `map_default_lng` / `map_default_zoom` (from `data/application_settings.txt` and `.env`).
2. When the admin opens the **Google Maps View** tab, `dashboard.js` fetches `GET /api/locations` (admin-authenticated so private veteran addresses/coordinates are never exposed to unauthenticated public users).
3. Veterans with saved `latitude` and `longitude` are plotted as interactive `google.maps.Marker` pins with `google.maps.InfoWindow` popups showing Veteran Code, Name, Blood Group, Address, Primary Family Contact, and a link to `veteran_profile.html`.
4. Veterans without GPS coordinates are listed gracefully in the **Location Directory** sidebar with a `+ GPS` quick-edit button.
5. Browser geolocation (`navigator.geolocation.getCurrentPosition`) is supported both for capturing coordinates during Veteran Registration and for centering the map on the admin's current location.

*(Note: During the Phase 1 codebase audit, the previous prototype was found to be using Leaflet/OpenStreetMap rather than Google Maps. Phase 1 implements genuine Google Maps JavaScript API integration without inventing an API key.)*

---

## 2. How to Configure Your Google Maps API Key
If `GOOGLE_MAPS_API_KEY` is blank in `.env`, the dashboard will clearly display a **Google Maps API Key Not Configured** notice instead of failing silently or inventing a key.

To enable live Google Maps tiles:
1. Open [Google Cloud Console](https://console.cloud.google.com/) and create/select a project.
2. Enable the **Maps JavaScript API**.
3. Create an API key (optionally restrict it to HTTP referrers such as `http://localhost:8080/*`).
4. Open `.env` in `Vridha-Mitra-/` and set:
   ```env
   GOOGLE_MAPS_API_KEY=your_actual_google_maps_api_key
   ```
5. Restart `vridhamitra_server` and refresh `http://localhost:8080/dashboard.html`.
