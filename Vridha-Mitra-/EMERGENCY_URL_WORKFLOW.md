# VridhaMitra — Emergency URL Workflow

## End-to-End Flow: Registration to QR Scan

```text
1. Admin registers Veteran (POST /api/veterans)
        |
        v
2. VeteranManager saves veteran to data/veterans.txt
   FamilyManager saves contacts to data/family_members.txt
        |
        v
3. EmergencyLinkManager calls TokenManager:
   - Generates 24 random bytes via OS CSPRNG -> 32-char URL-safe token
   - Computes SHA-256(token) + encrypted cipher -> saves in data/emergency_tokens.txt
   - Builds URL: <PUBLIC_BASE_URL or request Origin>/emergency/<token>
        |
        v
4. Dashboard displays Emergency Access Card:
   - Veteran ID (e.g. VM-0001) + Emergency URL
   - Copy URL, QR Code Preview, Download PNG, Print ID Card
   - Regenerate Link / Revoke Link controls
        |
        v
5. Responder scans QR code with phone camera -> opens GET /emergency/<token>
        |
        v
6. C++ Backend serves emergency_profile.html -> fetches GET /api/emergency/<token>
   - Rate-limited (30 req / 60s per IP)
   - Validates token format & SHA-256 lookup in data/emergency_tokens.txt
   - Checks status == "active" and veteran emergency_consent == true
        |
        +--> Valid & Active: displays Veteran Name, ID, Age, Gender, Blood Group,
        |    Allergies, Conditions, Medical Instructions, City/State & Family Phone Call buttons
        |
        +--> Revoked (410) / Invalid (404) / Consent Disabled (403):
             displays clear error screen + 112 emergency helpline button
```

## Configurable Base URL (`PUBLIC_BASE_URL`)
- **Production / Deployed Domain:** Set `PUBLIC_BASE_URL=https://your-domain.com` in `.env` (HTTPS required for secure public deployment).
- **Local Wi-Fi / LAN Testing:** Leave `PUBLIC_BASE_URL` blank and open the dashboard via your PC's LAN IP (e.g., `http://192.168.x.x:8080/dashboard.html`) so generated URLs embed the LAN IP rather than `localhost`.
- **Localhost Warning:** `localhost` URLs only resolve on the same computer; the UI explicitly warns the admin when a link uses `localhost`.
