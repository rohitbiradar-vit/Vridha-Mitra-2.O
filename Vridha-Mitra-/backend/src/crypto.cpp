#include "crypto.hpp"

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <sstream>

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
  #include <wincrypt.h>
#endif

#include "json.hpp"

namespace vridhamitra {
namespace crypto {

namespace {

inline uint32_t rotr(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32 - n));
}

const uint32_t kSha256K[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U, 0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
};

void sha256Transform(uint32_t state[8], const uint8_t block[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = (static_cast<uint32_t>(block[i * 4]) << 24) |
               (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
               (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
               (static_cast<uint32_t>(block[i * 4 + 3]));
    }
    for (int i = 16; i < 64; ++i) {
        uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t e = state[4], f = state[5], g = state[6], h = state[7];

    for (int i = 0; i < 64; ++i) {
        uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + S1 + ch + kSha256K[i] + w[i];
        uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = S0 + maj;

        h = g; g = f; f = e; e = d + temp1;
        d = c; c = b; b = a; a = temp1 + temp2;
    }

    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

std::vector<uint8_t> pbkdf2Sha256(const std::string& password,
                                    const uint8_t* salt,
                                    size_t saltLen,
                                    int iterations,
                                    size_t dkLen) {
    std::vector<uint8_t> dk;
    dk.reserve(dkLen);
    uint32_t blockIndex = 1;

    while (dk.size() < dkLen) {
        std::string msg(reinterpret_cast<const char*>(salt), saltLen);
        msg.push_back(static_cast<char>((blockIndex >> 24) & 0xFF));
        msg.push_back(static_cast<char>((blockIndex >> 16) & 0xFF));
        msg.push_back(static_cast<char>((blockIndex >> 8) & 0xFF));
        msg.push_back(static_cast<char>(blockIndex & 0xFF));

        std::vector<uint8_t> u = hmacSha256Raw(password, msg);
        std::vector<uint8_t> t = u;

        for (int iter = 1; iter < iterations; ++iter) {
            std::string uStr(reinterpret_cast<const char*>(u.data()), u.size());
            u = hmacSha256Raw(password, uStr);
            for (size_t j = 0; j < t.size(); ++j) {
                t[j] ^= u[j];
            }
        }

        for (size_t j = 0; j < t.size() && dk.size() < dkLen; ++j) {
            dk.push_back(t[j]);
        }
        ++blockIndex;
    }
    return dk;
}

} // namespace

bool generateRandomBytes(uint8_t* out, size_t len) {
    if (len == 0) return true;
#ifdef _WIN32
    HCRYPTPROV prov = 0;
    if (CryptAcquireContextA(&prov, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        BOOL ok = CryptGenRandom(prov, static_cast<DWORD>(len), out);
        CryptReleaseContext(prov, 0);
        if (ok) return true;
    }
    return false;
#else
    std::ifstream urandom("/dev/urandom", std::ios::binary);
    if (!urandom.is_open()) return false;
    urandom.read(reinterpret_cast<char*>(out), static_cast<std::streamsize>(len));
    return urandom.good();
#endif
}

std::string base64UrlEncode(const uint8_t* data, size_t len) {
    static const char* kAlphabet =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t b0 = data[i];
        uint32_t b1 = (i + 1 < len) ? data[i + 1] : 0;
        uint32_t b2 = (i + 2 < len) ? data[i + 2] : 0;
        uint32_t triple = (b0 << 16) | (b1 << 8) | b2;

        out.push_back(kAlphabet[(triple >> 18) & 0x3F]);
        out.push_back(kAlphabet[(triple >> 12) & 0x3F]);
        if (i + 1 < len) out.push_back(kAlphabet[(triple >> 6) & 0x3F]);
        if (i + 2 < len) out.push_back(kAlphabet[triple & 0x3F]);
    }
    return out;
}

std::string base64UrlEncode(const std::string& data) {
    return base64UrlEncode(reinterpret_cast<const uint8_t*>(data.data()), data.size());
}

bool base64UrlDecode(const std::string& encoded, std::string& out) {
    auto valOf = [](char c) -> int {
        if (c >= 'A' && c <= 'Z') return c - 'A';
        if (c >= 'a' && c <= 'z') return c - 'a' + 26;
        if (c >= '0' && c <= '9') return c - '0' + 52;
        if (c == '-' || c == '+') return 62;
        if (c == '_' || c == '/') return 63;
        return -1;
    };

    out.clear();
    if (encoded.empty()) return true;
    size_t len = encoded.size();
    while (len > 0 && encoded[len - 1] == '=') --len;
    if (len % 4 == 1) return false;

    for (size_t i = 0; i < len; i += 4) {
        int v0 = valOf(encoded[i]);
        int v1 = (i + 1 < len) ? valOf(encoded[i + 1]) : -1;
        int v2 = (i + 2 < len) ? valOf(encoded[i + 2]) : 0;
        int v3 = (i + 3 < len) ? valOf(encoded[i + 3]) : 0;
        if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) return false;

        uint32_t triple = (static_cast<uint32_t>(v0) << 18) |
                          (static_cast<uint32_t>(v1) << 12) |
                          (static_cast<uint32_t>(v2) << 6) |
                          static_cast<uint32_t>(v3);

        out.push_back(static_cast<char>((triple >> 16) & 0xFF));
        if (i + 2 < len) out.push_back(static_cast<char>((triple >> 8) & 0xFF));
        if (i + 3 < len) out.push_back(static_cast<char>(triple & 0xFF));
    }
    return true;
}

std::string toHex(const uint8_t* data, size_t len) {
    static const char* kHex = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out.push_back(kHex[(data[i] >> 4) & 0x0F]);
        out.push_back(kHex[data[i] & 0x0F]);
    }
    return out;
}

bool fromHex(const std::string& hex, std::vector<uint8_t>& out) {
    if (hex.size() % 2 != 0) return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    out.clear();
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = nibble(hex[i]);
        int lo = nibble(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return true;
}

bool constantTimeEqual(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    }
    return diff == 0;
}

std::string generateSecureToken(size_t numBytes) {
    std::vector<uint8_t> buf(numBytes, 0);
    if (!generateRandomBytes(buf.data(), buf.size())) {
        // Fallback entropy only if OS CSPRNG fails unexpectedly
        uint64_t t = static_cast<uint64_t>(std::time(nullptr));
        for (size_t i = 0; i < buf.size(); ++i) {
            t = t * 6364136223846793005ULL + 1442695040888963407ULL;
            buf[i] = static_cast<uint8_t>((t >> 24) & 0xFF);
        }
    }
    return base64UrlEncode(buf.data(), buf.size());
}

std::string generateUuidV4() {
    uint8_t b[16] = {0};
    generateRandomBytes(b, sizeof(b));
    b[6] = static_cast<uint8_t>((b[6] & 0x0F) | 0x40);
    b[8] = static_cast<uint8_t>((b[8] & 0x3F) | 0x80);
    std::string hex = toHex(b, sizeof(b));
    return hex.substr(0, 8) + "-" + hex.substr(8, 4) + "-" +
           hex.substr(12, 4) + "-" + hex.substr(16, 4) + "-" + hex.substr(20, 12);
}

std::vector<uint8_t> sha256Raw(const uint8_t* data, size_t len) {
    uint32_t state[8] = {
        0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
        0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U
    };

    uint8_t block[64];
    size_t i = 0;
    while (i + 64 <= len) {
        sha256Transform(state, data + i);
        i += 64;
    }

    size_t rem = len - i;
    std::memset(block, 0, sizeof(block));
    if (rem > 0) std::memcpy(block, data + i, rem);
    block[rem] = 0x80;

    if (rem >= 56) {
        sha256Transform(state, block);
        std::memset(block, 0, sizeof(block));
    }

    uint64_t bitLen = static_cast<uint64_t>(len) * 8ULL;
    for (int j = 0; j < 8; ++j) {
        block[56 + j] = static_cast<uint8_t>((bitLen >> ((7 - j) * 8)) & 0xFF);
    }
    sha256Transform(state, block);

    std::vector<uint8_t> digest(32);
    for (int j = 0; j < 8; ++j) {
        digest[j * 4]     = static_cast<uint8_t>((state[j] >> 24) & 0xFF);
        digest[j * 4 + 1] = static_cast<uint8_t>((state[j] >> 16) & 0xFF);
        digest[j * 4 + 2] = static_cast<uint8_t>((state[j] >> 8) & 0xFF);
        digest[j * 4 + 3] = static_cast<uint8_t>(state[j] & 0xFF);
    }
    return digest;
}

std::string sha256Hex(const std::string& input) {
    std::vector<uint8_t> d = sha256Raw(reinterpret_cast<const uint8_t*>(input.data()), input.size());
    return toHex(d.data(), d.size());
}

std::vector<uint8_t> hmacSha256Raw(const std::string& key, const std::string& message) {
    uint8_t kPad[64];
    std::memset(kPad, 0, sizeof(kPad));

    if (key.size() > 64) {
        std::vector<uint8_t> kh = sha256Raw(reinterpret_cast<const uint8_t*>(key.data()), key.size());
        std::memcpy(kPad, kh.data(), kh.size());
    } else if (!key.empty()) {
        std::memcpy(kPad, key.data(), key.size());
    }

    std::vector<uint8_t> inner(64 + message.size());
    for (int i = 0; i < 64; ++i) inner[i] = static_cast<uint8_t>(kPad[i] ^ 0x36);
    if (!message.empty()) {
        std::memcpy(&inner[64], message.data(), message.size());
    }
    std::vector<uint8_t> innerHash = sha256Raw(inner.data(), inner.size());

    std::vector<uint8_t> outer(64 + 32);
    for (int i = 0; i < 64; ++i) outer[i] = static_cast<uint8_t>(kPad[i] ^ 0x5C);
    std::memcpy(&outer[64], innerHash.data(), 32);

    return sha256Raw(outer.data(), outer.size());
}

std::string hmacSha256Hex(const std::string& key, const std::string& message) {
    std::vector<uint8_t> mac = hmacSha256Raw(key, message);
    return toHex(mac.data(), mac.size());
}

bool isPbkdf2Hash(const std::string& stored) {
    return stored.compare(0, 15, "$pbkdf2-sha256$") == 0;
}

std::string hashPassword(const std::string& password, int iterations) {
    uint8_t salt[16] = {0};
    generateRandomBytes(salt, sizeof(salt));
    std::vector<uint8_t> dk = pbkdf2Sha256(password, salt, sizeof(salt), iterations, 32);

    std::ostringstream oss;
    oss << "$pbkdf2-sha256$" << iterations << "$"
        << toHex(salt, sizeof(salt)) << "$"
        << toHex(dk.data(), dk.size());
    return oss.str();
}

bool verifyPassword(const std::string& password, const std::string& storedHash) {
    if (!isPbkdf2Hash(storedHash)) {
        return constantTimeEqual(password, storedHash);
    }

    // Parse: $pbkdf2-sha256$<iterations>$<salt_hex>$<hash_hex>
    std::string rest = storedHash.substr(15);
    size_t d1 = rest.find('$');
    if (d1 == std::string::npos) return false;
    size_t d2 = rest.find('$', d1 + 1);
    if (d2 == std::string::npos) return false;

    int iterations = std::atoi(rest.substr(0, d1).c_str());
    if (iterations <= 0 || iterations > 500000) return false;

    std::string saltHex = rest.substr(d1 + 1, d2 - d1 - 1);
    std::string hashHex = rest.substr(d2 + 1);

    std::vector<uint8_t> salt;
    if (!fromHex(saltHex, salt) || salt.empty()) return false;

    std::vector<uint8_t> dk = pbkdf2Sha256(password, salt.data(), salt.size(), iterations, 32);
    return constantTimeEqual(toHex(dk.data(), dk.size()), hashHex);
}

std::string createAccessToken(const AccessTokenClaims& claims, const std::string& secret) {
    JsonValue payload = JsonValue::object();
    payload["uid"] = claims.user_id;
    payload["email"] = claims.email;
    payload["role"] = claims.role;
    payload["sid"] = claims.session_id;
    payload["iat"] = static_cast<int64_t>(claims.issued_at);
    payload["exp"] = static_cast<int64_t>(claims.expires_at);

    std::string bodyB64 = base64UrlEncode(payload.dump());
    std::vector<uint8_t> sig = hmacSha256Raw(secret, bodyB64);
    std::string sigB64 = base64UrlEncode(sig.data(), sig.size());
    return bodyB64 + "." + sigB64;
}

bool verifyAccessToken(const std::string& token,
                       const std::string& secret,
                       AccessTokenClaims& outClaims,
                       bool& expired) {
    expired = false;
    size_t dot = token.find('.');
    if (dot == std::string::npos || token.find('.', dot + 1) != std::string::npos) {
        return false;
    }

    std::string bodyB64 = token.substr(0, dot);
    std::string sigB64 = token.substr(dot + 1);

    std::vector<uint8_t> expectedSig = hmacSha256Raw(secret, bodyB64);
    std::string expectedB64 = base64UrlEncode(expectedSig.data(), expectedSig.size());
    if (!constantTimeEqual(sigB64, expectedB64)) {
        return false;
    }

    std::string jsonStr;
    if (!base64UrlDecode(bodyB64, jsonStr)) return false;

    JsonValue payload;
    std::string err;
    if (!JsonValue::parse(jsonStr, payload, err) || !payload.isObject()) return false;

    const JsonValue* uidVal = payload.get("uid");
    const JsonValue* expVal = payload.get("exp");
    const JsonValue* iatVal = payload.get("iat");
    if (!uidVal || !uidVal->isInt() || !expVal || !expVal->isInt()) return false;

    outClaims.user_id = static_cast<int>(uidVal->asInt());
    outClaims.issued_at = iatVal && iatVal->isInt() ? iatVal->asInt() : 0;
    outClaims.expires_at = expVal->asInt();
    if (!payload.getRequiredString("email", outClaims.email) ||
        !payload.getRequiredString("role", outClaims.role) ||
        !payload.getRequiredString("sid", outClaims.session_id)) {
        return false;
    }

    long long now = static_cast<long long>(std::time(nullptr));
    if (now > outClaims.expires_at) {
        expired = true;
        return false;
    }
    return true;
}

std::string encryptSecret(const std::string& plaintext, const std::string& key) {
    uint8_t iv[16] = {0};
    generateRandomBytes(iv, sizeof(iv));
    std::string ivHex = toHex(iv, sizeof(iv));

    std::vector<uint8_t> keystream;
    keystream.reserve(plaintext.size() + 32);
    uint32_t counter = 0;
    while (keystream.size() < plaintext.size()) {
        std::vector<uint8_t> block = hmacSha256Raw(key, ivHex + ":" + std::to_string(counter++));
        keystream.insert(keystream.end(), block.begin(), block.end());
    }

    std::vector<uint8_t> cipher(plaintext.size());
    for (size_t i = 0; i < plaintext.size(); ++i) {
        cipher[i] = static_cast<uint8_t>(static_cast<uint8_t>(plaintext[i]) ^ keystream[i]);
    }
    std::string cipherHex = toHex(cipher.data(), cipher.size());
    std::string tagHex = hmacSha256Hex(key, ivHex + ":" + cipherHex);
    return ivHex + ":" + cipherHex + ":" + tagHex;
}

bool decryptSecret(const std::string& cipherBundle, const std::string& key, std::string& outPlaintext) {
    size_t c1 = cipherBundle.find(':');
    if (c1 == std::string::npos) return false;
    size_t c2 = cipherBundle.find(':', c1 + 1);
    if (c2 == std::string::npos) return false;

    std::string ivHex = cipherBundle.substr(0, c1);
    std::string cipherHex = cipherBundle.substr(c1 + 1, c2 - c1 - 1);
    std::string tagHex = cipherBundle.substr(c2 + 1);

    std::string expectedTag = hmacSha256Hex(key, ivHex + ":" + cipherHex);
    if (!constantTimeEqual(tagHex, expectedTag)) {
        return false;
    }

    std::vector<uint8_t> cipher;
    if (!fromHex(cipherHex, cipher)) return false;

    std::vector<uint8_t> keystream;
    keystream.reserve(cipher.size() + 32);
    uint32_t counter = 0;
    while (keystream.size() < cipher.size()) {
        std::vector<uint8_t> block = hmacSha256Raw(key, ivHex + ":" + std::to_string(counter++));
        keystream.insert(keystream.end(), block.begin(), block.end());
    }

    outPlaintext.resize(cipher.size());
    for (size_t i = 0; i < cipher.size(); ++i) {
        outPlaintext[i] = static_cast<char>(cipher[i] ^ keystream[i]);
    }
    return true;
}

} // namespace crypto
} // namespace vridhamitra
