# VridhaMitra — Emergency Token Security & Privacy Design

## 1. Cryptographic Token Generation (`TokenManager`)
- **Entropy Source:** Uses `crypto::generateSecureToken(24)` backed by the operating system's CSPRNG (`CryptGenRandom` via Windows CryptoAPI on Windows, `/dev/urandom` on Linux/macOS).
- **Encoding & Length:** 24 random bytes (192 bits of entropy) encoded in URL-safe Base64 (32 characters using `A-Z`, `a-z`, `0-9`, `-`, `_`).
- **Predictability Prevention:** Sequential IDs (`1`, `VM-0001`), timestamps, and `rand()` are never used as access tokens.
- **Uniqueness Check:** Every generated token's SHA-256 digest is verified against all existing digests in `data/emergency_tokens.txt`.

---

## 2. Persistence Without Plaintext Token Exposure
`data/emergency_tokens.txt` stores only minimal mapping metadata:
`id|veteran_id|veteran_code|token_hash|token_cipher|status|created_at|revoked_at|updated_at`

- **Lookup (`token_hash`):** Public requests hash the incoming token with `SHA-256` and match against `token_hash`.
- **Authorized Retrieval (`token_cipher`):** Encrypted using `crypto::encryptSecret` (HMAC-keyed stream + authentication tag) so only authenticated admins can retrieve/print the active URL via `GET /api/veterans/{id}/emergency-link`. Raw tokens are never stored in plaintext on disk or printed in server logs.

---

## 3. Revocation, Regeneration, Consent & Privacy
1. **Instant Revocation:** `POST /api/veterans/{id}/revoke-emergency-link` marks all active tokens for that veteran `revoked` via atomic `.tmp` replacement. Subsequent scans return HTTP `410 Gone` (`TOKEN_REVOKED`).
2. **Safe Regeneration:** `POST /api/veterans/{id}/regenerate-emergency-link` atomically revokes the old token and issues a brand-new 192-bit token in one update.
3. **Consent Gate:** Veterans have an `emergency_consent` flag. If disabled, `GET /api/emergency/{token}` returns HTTP `403` (`CONSENT_DISABLED`) and refuses to publish medical/contact info.
4. **Minimum-Data Public Response:** `GET /api/emergency/{token}` exposes **only** `veteran_code`, `full_name`, `age`, `gender`, `blood_group`, `allergies`, `medical_conditions`, `medical_instructions`, `city`, `state`, and `family_contacts` (`full_name`, `relationship`, `mobile`, `is_primary`). It **never** exposes admin accounts, file paths, veteran email, street address, postal code, or GPS coordinates.
5. **Rate Limiting & HTTP Headers:** Public `/emergency/*` and `/api/emergency/*` routes enforce a per-IP sliding-window `RateLimiter` (30 requests / 60s -> `429 Too Many Requests`), `Cache-Control: no-store`, and `Referrer-Policy: no-referrer`.
6. **Production HTTPS Note:** When deployed publicly beyond localhost/LAN, serve behind TLS/HTTPS (e.g., Nginx/Caddy reverse proxy with `X-Forwarded-Proto: https` and `PUBLIC_BASE_URL=https://your-domain.com`) to protect tokens in transit.
