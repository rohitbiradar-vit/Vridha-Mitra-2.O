#ifndef VRIDHAMITRA_API_ROUTES_HPP
#define VRIDHAMITRA_API_ROUTES_HPP

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "auth_manager.hpp"
#include "crypto.hpp"
#include "dashboard_manager.hpp"
#include "dsa/algorithms.hpp"
#include "emergency_link_manager.hpp"
#include "family_manager.hpp"
#include "file_manager.hpp"
#include "http_server.hpp"
#include "json.hpp"
#include "rate_limiter.hpp"
#include "veteran_manager.hpp"

namespace vridhamitra {

struct ServerContext {
    FileManager& file_manager;
    VeteranManager& veteran_manager;
    FamilyManager& family_manager;
    AuthenticationManager& auth_manager;
    DashboardManager& dashboard_manager;
    EmergencyLinkManager& emergency_link_manager;
    RateLimiter emergency_limiter;
    std::string google_maps_api_key;

    ServerContext(FileManager& fm,
                  VeteranManager& vm,
                  FamilyManager& fam,
                  AuthenticationManager& auth,
                  DashboardManager& dash,
                  EmergencyLinkManager& elm,
                  const std::string& mapsKey = "")
        : file_manager(fm),
          veteran_manager(vm),
          family_manager(fam),
          auth_manager(auth),
          dashboard_manager(dash),
          emergency_link_manager(elm),
          emergency_limiter(30, 60),
          google_maps_api_key(mapsKey) {}
};

namespace detail {

inline std::string toLower(const std::string& s) {
    std::string out = s;
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(out[i])));
    }
    return out;
}

inline void sendError(HttpResponse& res, int status, const std::string& detail, const std::string& code = "") {
    JsonValue obj = JsonValue::object();
    obj["success"] = false;
    obj["detail"] = detail;
    if (!code.empty()) {
        obj["code"] = code;
    }
    res.setJson(status, obj);
}

inline bool parseJsonBody(const HttpRequest& req, HttpResponse& res, JsonValue& out) {
    std::string parseErr;
    if (!JsonValue::parse(req.body, out, parseErr) || !out.isObject()) {
        sendError(res, 400, "Invalid JSON payload: " + parseErr);
        return false;
    }
    return true;
}

inline std::string extractBearerToken(const HttpRequest& req) {
    std::string auth = req.getHeader("authorization");
    if (auth.size() > 7 &&
        (auth.compare(0, 7, "Bearer ") == 0 || auth.compare(0, 7, "bearer ") == 0)) {
        return auth.substr(7);
    }
    return "";
}

inline bool authenticateAdmin(ServerContext& ctx,
                              const HttpRequest& req,
                              HttpResponse& res,
                              crypto::AccessTokenClaims& outClaims) {
    std::string token = extractBearerToken(req);
    std::string err, code;
    if (!ctx.auth_manager.authenticateToken(token, outClaims, err, code)) {
        sendError(res, 401, err, code);
        return false;
    }
    return true;
}

inline bool readOptionalStringAllowEmpty(const JsonValue& obj, const std::string& key, std::string& out) {
    const JsonValue* v = obj.get(key);
    if (!v || v->isNull()) return false;
    if (v->isString()) {
        out = v->asString();
        return true;
    }
    if (v->isInt()) {
        out = std::to_string(v->asInt());
        return true;
    }
    return false;
}

inline bool readOptionalBool(const JsonValue& obj, const std::string& key, bool& out) {
    const JsonValue* v = obj.get(key);
    if (!v || v->isNull()) return false;
    if (v->isBool()) {
        out = v->asBool();
        return true;
    }
    if (v->isString()) {
        std::string s = toLower(v->asString());
        if (s == "true" || s == "1" || s == "primary" || s == "yes" || s == "active") {
            out = true;
            return true;
        }
        if (s == "false" || s == "0" || s == "secondary" || s == "no" || s == "inactive") {
            out = false;
            return true;
        }
    }
    if (v->isInt()) {
        out = (v->asInt() != 0);
        return true;
    }
    return false;
}

inline JsonValue familyMemberToJson(const FamilyMember& f) {
    JsonValue obj = JsonValue::object();
    obj["id"] = f.getId();
    obj["veteran_id"] = f.getVeteranId();
    obj["veteran_code"] = f.getVeteranCode();
    obj["full_name"] = f.getFullName();
    obj["relationship"] = f.getRelationship();
    obj["mobile"] = f.getMobile();
    obj["email"] = f.getEmail();
    obj["is_primary"] = f.isPrimary();
    obj["contact_priority"] = f.isPrimary() ? "Primary" : "Secondary";
    obj["created_at"] = f.getCreatedAt();
    obj["updated_at"] = f.getUpdatedAt();
    return obj;
}

inline JsonValue veteranToJson(const Veteran& v, const std::vector<FamilyMember>* familyList = nullptr) {
    JsonValue obj = JsonValue::object();
    obj["id"] = v.getId();
    obj["user_id"] = v.getId();
    obj["veteran_code"] = v.getVeteranCode();
    obj["full_name"] = v.getFullName();
    obj["date_of_birth"] = v.getDateOfBirth();
    obj["age"] = v.getAge();
    obj["gender"] = v.getGender();
    obj["mobile"] = v.getMobile();
    obj["email"] = v.getEmail();
    obj["blood_group"] = v.getBloodGroup();
    obj["allergies"] = v.getAllergies();
    obj["medical_conditions"] = v.getMedicalConditions();
    obj["medical_instructions"] = v.getMedicalInstructions();
    obj["address"] = v.getAddress();
    obj["city"] = v.getCity();
    obj["state"] = v.getState();
    obj["postal_code"] = v.getPostalCode();
    obj["has_coordinates"] = v.hasCoordinates();
    if (v.hasCoordinates()) {
        obj["latitude"] = v.getLatitude();
        obj["longitude"] = v.getLongitude();
    } else {
        obj["latitude"] = JsonValue(nullptr);
        obj["longitude"] = JsonValue(nullptr);
    }
    obj["is_active"] = v.isActive();
    obj["emergency_consent"] = v.hasEmergencyConsent();
    obj["status"] = v.isActive() ? "active" : "inactive";
    obj["created_at"] = v.getCreatedAt();
    obj["updated_at"] = v.getUpdatedAt();

    if (familyList != nullptr) {
        JsonValue fArr = JsonValue::array();
        std::string primaryName;
        std::string primaryMobile;
        for (size_t i = 0; i < familyList->size(); ++i) {
            fArr.push_back(familyMemberToJson((*familyList)[i]));
            if (primaryName.empty() || (*familyList)[i].isPrimary()) {
                primaryName = (*familyList)[i].getFullName() + " (" + (*familyList)[i].getRelationship() + ")";
                primaryMobile = (*familyList)[i].getMobile();
            }
        }
        obj["family_members"] = fArr;
        obj["family_count"] = static_cast<int64_t>(familyList->size());
        obj["primary_contact_name"] = primaryName;
        obj["primary_contact_mobile"] = primaryMobile;
    }
    return obj;
}

inline JsonValue adminToJson(const Admin& a) {
    JsonValue obj = JsonValue::object();
    obj["user_id"] = a.getId();
    obj["id"] = a.getId();
    obj["username"] = a.getUsername();
    obj["full_name"] = a.getFullName();
    obj["email"] = a.getEmail();
    obj["mobile"] = a.getMobile();
    obj["designation"] = a.getDesignation();
    obj["role"] = "admin";
    obj["created_at"] = a.getCreatedAt();
    obj["last_login_at"] = a.getLastLoginAt();
    return obj;
}

inline std::string buildRequestOrigin(const HttpRequest& req) {
    std::string host = req.getHeader("host");
    if (host.empty()) return "";
    std::string proto = req.getHeader("x-forwarded-proto");
    if (proto.empty()) proto = "http";
    return proto + "://" + host;
}

inline JsonValue emergencyLinkToJson(const EmergencyLinkInfo& info) {
    JsonValue obj = JsonValue::object();
    obj["veteran_id"] = info.veteran_id;
    obj["veteran_code"] = info.veteran_code;
    obj["status"] = info.status;
    obj["emergency_url"] = info.emergency_url;
    obj["pc_ip"] = info.pc_ip;
    obj["suggested_pc_ip"] = info.suggested_pc_ip;
    obj["server_port"] = info.server_port;
    obj["created_at"] = info.created_at;
    obj["revoked_at"] = info.revoked_at;
    obj["has_active_token"] = info.has_active_token;
    obj["needs_ip_configuration"] = info.needs_ip_configuration;
    obj["using_public_base_url"] = info.using_public_base_url;
    return obj;
}

inline JsonValue publicEmergencyProfileToJson(const PublicEmergencyProfileData& p) {
    JsonValue obj = JsonValue::object();
    obj["veteran_code"] = p.veteran_code;
    obj["full_name"] = p.full_name;
    obj["age"] = p.age;
    obj["gender"] = p.gender;
    obj["blood_group"] = p.blood_group;
    obj["allergies"] = p.allergies;
    obj["medical_conditions"] = p.medical_conditions;
    obj["medical_instructions"] = p.medical_instructions;
    obj["city"] = p.city;
    obj["state"] = p.state;
    obj["last_updated"] = p.last_updated;

    JsonValue contacts = JsonValue::array();
    for (size_t i = 0; i < p.family_contacts.size(); ++i) {
        JsonValue c = JsonValue::object();
        c["full_name"] = p.family_contacts[i].full_name;
        c["relationship"] = p.family_contacts[i].relationship;
        c["mobile"] = p.family_contacts[i].mobile;
        c["is_primary"] = p.family_contacts[i].is_primary;
        contacts.push_back(c);
    }
    obj["family_contacts"] = contacts;
    return obj;
}

inline bool checkEmergencyRateLimit(ServerContext& ctx, const HttpRequest& req, HttpResponse& res) {
    int retryAfter = 0;
    std::string key = req.client_ip.empty() ? "unknown" : req.client_ip;
    if (!ctx.emergency_limiter.allow(key, retryAfter)) {
        res.headers["Retry-After"] = std::to_string(retryAfter);
        sendError(res, 429, "Too many emergency profile requests. Please wait a moment.", "RATE_LIMITED");
        return false;
    }
    return true;
}

inline std::vector<dsa::VeteranSummaryRecord> buildSortableSummaries(const std::vector<Veteran>& veterans) {
    std::vector<dsa::VeteranSummaryRecord> out;
    out.reserve(veterans.size());
    for (size_t i = 0; i < veterans.size(); ++i) {
        dsa::VeteranSummaryRecord r;
        r.user_id = veterans[i].getId();
        r.first_name = veterans[i].getFullName();
        r.last_name = "";
        r.email = veterans[i].getEmail();
        r.age = veterans[i].getAge();
        out.push_back(r);
    }
    return out;
}

} // namespace detail

inline void registerApiRoutes(HttpServer& server, ServerContext& ctx) {
    // -------------------------------------------------------------------------
    // Health, Config & Non-Sensitive Public Stats
    // -------------------------------------------------------------------------
    server.get("/api/health", [&ctx](const HttpRequest&, HttpResponse& res) {
        FileStorageDiagnostics diag = ctx.file_manager.getDiagnostics();
        JsonValue body = JsonValue::object();
        body["status"] = "ok";
        body["backend"] = "VridhaMitra C++14 OOP Server";
        body["storage"] = "C++ File Handling (data/)";
        body["mysql_required"] = false;
        body["phase"] = "Phase 1";
        body["data_dir"] = diag.data_dir;
        body["files_ok"] = (diag.veterans_file_ok && diag.family_file_ok && diag.admin_file_ok && diag.settings_file_ok);
        res.setJson(200, body);
    });

    server.get("/api/public/config", [&ctx](const HttpRequest&, HttpResponse& res) {
        ApplicationSettings st;
        std::string err;
        ctx.file_manager.loadSettings(st, err);

        JsonValue body = JsonValue::object();
        body["app_name"] = st.app_name;
        body["organization_name"] = st.organization_name;
        body["phase"] = st.phase;
        body["google_maps_configured"] = !ctx.google_maps_api_key.empty();
        body["google_maps_api_key"] = ctx.google_maps_api_key; // Empty if not configured; never invented
        body["map_default_lat"] = st.map_default_lat;
        body["map_default_lng"] = st.map_default_lng;
        body["map_default_zoom"] = st.map_default_zoom;
        res.setJson(200, body);
    });

    server.get("/api/public/stats", [&ctx](const HttpRequest&, HttpResponse& res) {
        DashboardOverviewStats st;
        std::string err;
        if (!ctx.dashboard_manager.computeOverviewStats(st, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        JsonValue body = JsonValue::object();
        body["total_veterans"] = st.total_veterans;
        body["total_family_members"] = st.total_family_members;
        body["active_veterans"] = st.active_veterans;
        body["emergency_history_count"] = st.emergency_history_count;
        res.setJson(200, body);
    });

    // -------------------------------------------------------------------------
    // Admin Setup, Authentication & Profile
    // -------------------------------------------------------------------------
    server.get("/api/auth/setup-status", [&ctx](const HttpRequest&, HttpResponse& res) {
        bool exists = false;
        std::string err;
        if (!ctx.auth_manager.hasAnyAdmin(exists, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        JsonValue body = JsonValue::object();
        body["admin_exists"] = exists;
        body["needs_setup"] = !exists;
        res.setJson(200, body);
    });

    server.post("/api/auth/setup", [&ctx](const HttpRequest& req, HttpResponse& res) {
        bool exists = false;
        std::string err;
        if (!ctx.auth_manager.hasAnyAdmin(exists, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        if (exists) {
            detail::sendError(res, 403, "An administrator account already exists. Please log in.");
            return;
        }

        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        AdminRegistrationInput input;
        payload.getOptionalString("username", input.username);
        payload.getOptionalString("full_name", input.full_name);
        payload.getOptionalString("email", input.email);
        payload.getOptionalString("mobile", input.mobile);
        payload.getOptionalString("password", input.password);
        payload.getOptionalString("designation", input.designation);

        Admin created;
        int status = 400;
        if (!ctx.auth_manager.registerAdmin(input, created, err, status)) {
            detail::sendError(res, status, err);
            return;
        }

        JsonValue ok = JsonValue::object();
        ok["success"] = true;
        ok["message"] = "Initial administrator account created securely.";
        ok["admin"] = detail::adminToJson(created);
        res.setJson(201, ok);
    });

    auto handleLogin = [&ctx](const HttpRequest& req, HttpResponse& res) {
        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        std::string identifier;
        if (!payload.getOptionalString("username", identifier)) {
            payload.getOptionalString("email", identifier);
        }
        std::string password;
        payload.getOptionalString("password", password);

        Admin adm;
        std::string token, sessionId, err;
        int status = 401;
        if (!ctx.auth_manager.login(identifier, password, adm, token, sessionId, err, status)) {
            detail::sendError(res, status, err);
            return;
        }

        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Login successful";
        body["access_token"] = token;
        body["token_type"] = "Bearer";
        body["expires_in"] = static_cast<int64_t>(ctx.auth_manager.tokenTtlSeconds());
        body["session_id"] = sessionId;
        body["user"] = detail::adminToJson(adm);
        res.setJson(200, body);
    };
    server.post("/api/login", handleLogin);
    server.post("/api/admin/login", handleLogin);

    server.post("/api/auth/logout", [&ctx](const HttpRequest& req, HttpResponse& res) {
        std::string token = detail::extractBearerToken(req);
        if (!token.empty()) {
            crypto::AccessTokenClaims claims;
            bool expired = false;
            if (crypto::verifyAccessToken(token, ctx.auth_manager.sessionSecret(), claims, expired) || expired) {
                ctx.auth_manager.logoutSession(claims.session_id);
            }
        }
        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Logged out successfully";
        res.setJson(200, body);
    });

    server.get("/api/auth/me", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        bool found = false;
        Admin adm;
        std::string err;
        if (!ctx.auth_manager.getAdminById(claims.user_id, found, adm, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        if (!found) {
            detail::sendError(res, 404, "Admin account not found");
            return;
        }
        res.setJson(200, detail::adminToJson(adm));
    });

    server.get("/api/admin/profile", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        bool found = false;
        Admin adm;
        std::string err;
        if (!ctx.auth_manager.getAdminById(claims.user_id, found, adm, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        if (!found) {
            detail::sendError(res, 404, "Admin profile not found");
            return;
        }

        JsonValue body = JsonValue::object();
        body["admin"] = detail::adminToJson(adm);
        body["diagnostics"] = JsonValue::object();
        FileStorageDiagnostics diag = ctx.file_manager.getDiagnostics();
        body["diagnostics"]["data_dir"] = diag.data_dir;
        body["diagnostics"]["veterans_file_ok"] = diag.veterans_file_ok;
        body["diagnostics"]["family_file_ok"] = diag.family_file_ok;
        body["diagnostics"]["admin_file_ok"] = diag.admin_file_ok;
        body["diagnostics"]["emergency_file_ok"] = diag.emergency_file_ok;
        body["diagnostics"]["emergency_tokens_file_ok"] = diag.emergency_tokens_file_ok;
        body["diagnostics"]["settings_file_ok"] = diag.settings_file_ok;
        body["diagnostics"]["invalid_veteran_lines"] = diag.invalid_veteran_lines;
        body["diagnostics"]["invalid_family_lines"] = diag.invalid_family_lines;
        body["diagnostics"]["invalid_token_lines"] = diag.invalid_token_lines;
        res.setJson(200, body);
    });

    server.put("/api/admin/profile", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        std::string fullName, mobile, designation, newPass;
        payload.getOptionalString("full_name", fullName);
        payload.getOptionalString("mobile", mobile);
        payload.getOptionalString("designation", designation);
        payload.getOptionalString("new_password", newPass);

        Admin updated;
        std::string err;
        int status = 400;
        if (!ctx.auth_manager.updateAdminProfile(claims.user_id, fullName, mobile, designation, newPass, updated, err, status)) {
            detail::sendError(res, status, err);
            return;
        }
        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Admin profile updated.";
        body["admin"] = detail::adminToJson(updated);
        res.setJson(200, body);
    });

    server.post("/api/admin/create", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        AdminRegistrationInput input;
        payload.getOptionalString("username", input.username);
        payload.getOptionalString("full_name", input.full_name);
        payload.getOptionalString("email", input.email);
        payload.getOptionalString("mobile", input.mobile);
        payload.getOptionalString("password", input.password);
        payload.getOptionalString("designation", input.designation);

        Admin created;
        std::string err;
        int status = 400;
        if (!ctx.auth_manager.registerAdmin(input, created, err, status)) {
            detail::sendError(res, status, err);
            return;
        }
        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "New admin created.";
        body["admin"] = detail::adminToJson(created);
        res.setJson(201, body);
    });

    // -------------------------------------------------------------------------
    // Application Settings
    // -------------------------------------------------------------------------
    server.get("/api/settings", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        ApplicationSettings st;
        std::string err;
        if (!ctx.file_manager.loadSettings(st, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        JsonValue body = JsonValue::object();
        body["app_name"] = st.app_name;
        body["organization_name"] = st.organization_name;
        body["default_city"] = st.default_city;
        body["default_state"] = st.default_state;
        body["map_default_lat"] = st.map_default_lat;
        body["map_default_lng"] = st.map_default_lng;
        body["map_default_zoom"] = st.map_default_zoom;
        body["emergency_helpline"] = st.emergency_helpline;
        body["phase"] = st.phase;
        res.setJson(200, body);
    });

    server.put("/api/settings", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        ApplicationSettings st;
        std::string err;
        ctx.file_manager.loadSettings(st, err);

        payload.getOptionalString("app_name", st.app_name);
        payload.getOptionalString("organization_name", st.organization_name);
        payload.getOptionalString("default_city", st.default_city);
        payload.getOptionalString("default_state", st.default_state);
        payload.getOptionalString("emergency_helpline", st.emergency_helpline);

        double lat = 0.0, lng = 0.0;
        if (payload.getRequiredDouble("map_default_lat", lat)) st.map_default_lat = lat;
        if (payload.getRequiredDouble("map_default_lng", lng)) st.map_default_lng = lng;
        bool badZoom = false;
        int z = 0;
        if (payload.getOptionalInt("map_default_zoom", z, badZoom) && !badZoom && z >= 1 && z <= 20) {
            st.map_default_zoom = z;
        }

        if (!ctx.file_manager.saveSettings(st, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        JsonValue ok = JsonValue::object();
        ok["success"] = true;
        ok["message"] = "Application settings saved to data/application_settings.txt";
        res.setJson(200, ok);
    });

    // -------------------------------------------------------------------------
    // Veteran Registration, Listing, Binary Search, Profile, Update & Delete
    // -------------------------------------------------------------------------
    auto handleRegisterVeteran = [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        VeteranRegistrationInput input;
        payload.getOptionalString("veteran_code", input.veteran_code);
        payload.getOptionalString("full_name", input.full_name);
        payload.getOptionalString("date_of_birth", input.date_of_birth);

        bool invalidAge = false;
        input.has_age = payload.getOptionalInt("age", input.age, invalidAge);
        if (invalidAge) {
            detail::sendError(res, 400, "Invalid integer for age.");
            return;
        }

        payload.getOptionalString("gender", input.gender);
        payload.getOptionalString("mobile", input.mobile);
        payload.getOptionalString("email", input.email);
        payload.getOptionalString("blood_group", input.blood_group);
        payload.getOptionalString("allergies", input.allergies);
        payload.getOptionalString("medical_conditions", input.medical_conditions);
        payload.getOptionalString("medical_instructions", input.medical_instructions);
        payload.getOptionalString("address", input.address);
        payload.getOptionalString("city", input.city);
        payload.getOptionalString("state", input.state);
        payload.getOptionalString("postal_code", input.postal_code);

        double lat = 0.0, lng = 0.0;
        if (payload.getRequiredDouble("latitude", lat) && payload.getRequiredDouble("longitude", lng)) {
            input.has_coordinates = true;
            input.latitude = lat;
            input.longitude = lng;
        }
        detail::readOptionalBool(payload, "is_active", input.is_active);
        detail::readOptionalBool(payload, "emergency_consent", input.emergency_consent);

        Veteran created;
        std::string err;
        int status = 400;
        if (!ctx.veteran_manager.registerVeteran(input, created, err, status)) {
            detail::sendError(res, status, err);
            return;
        }

        // Attach optional family_members array submitted during registration
        std::vector<FamilyMember> addedFamily;
        const JsonValue* famArr = payload.get("family_members");
        if (famArr && famArr->isArray()) {
            const auto& items = famArr->asArray();
            for (size_t i = 0; i < items.size(); ++i) {
                if (!items[i].isObject()) continue;
                FamilyMemberInput fmIn;
                fmIn.veteran_id = created.getId();
                items[i].getOptionalString("full_name", fmIn.full_name);
                items[i].getOptionalString("relationship", fmIn.relationship);
                items[i].getOptionalString("mobile", fmIn.mobile);
                items[i].getOptionalString("email", fmIn.email);
                detail::readOptionalBool(items[i], "is_primary", fmIn.is_primary);
                if (fmIn.full_name.empty() || fmIn.mobile.empty()) continue;
                if (fmIn.relationship.empty()) fmIn.relationship = "Family";

                FamilyMember fmOut;
                std::string fmErr;
                int fmStatus = 400;
                if (ctx.family_manager.addFamilyMember(fmIn, fmOut, fmErr, fmStatus)) {
                    addedFamily.push_back(fmOut);
                }
            }
        }

        std::string optionalPcIp;
        payload.getOptionalString("pc_ip", optionalPcIp);

        EmergencyLinkInfo linkInfo;
        std::string linkErr;
        int linkStatus = 200;
        ctx.emergency_link_manager.ensureActiveLinkForVeteran(
            created.getId(),
            optionalPcIp,
            linkInfo,
            linkErr,
            linkStatus
        );

        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Veteran registered successfully (" + created.getVeteranCode() + ").";
        body["veteran"] = detail::veteranToJson(created, &addedFamily);
        body["emergency_link"] = detail::emergencyLinkToJson(linkInfo);
        res.setJson(201, body);
    };

    server.post("/api/veterans", handleRegisterVeteran);
    server.post("/api/veterans/register", handleRegisterVeteran);

    server.get("/api/veterans", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        std::vector<Veteran> veterans;
        std::string err;
        if (!ctx.veteran_manager.getAllVeterans(veterans, err)) {
            detail::sendError(res, 500, err);
            return;
        }

        std::vector<FamilyMember> allFamily;
        ctx.family_manager.getAllFamilyMembers(allFamily, err);
        std::map<int, std::vector<FamilyMember>> familyByVet;
        for (size_t i = 0; i < allFamily.size(); ++i) {
            familyByVet[allFamily[i].getVeteranId()].push_back(allFamily[i]);
        }

        std::string searchQ = detail::toLower(req.getQueryParam("search"));
        std::string bloodFilter = req.getQueryParam("blood_group");
        std::string statusFilter = detail::toLower(req.getQueryParam("status"));
        std::string cityFilter = detail::toLower(req.getQueryParam("city"));

        std::vector<Veteran> filtered;
        for (size_t i = 0; i < veterans.size(); ++i) {
            const Veteran& v = veterans[i];
            if (!bloodFilter.empty() && bloodFilter != "all" && v.getBloodGroup() != bloodFilter) continue;
            if (!statusFilter.empty() && statusFilter != "all") {
                if (statusFilter == "active" && !v.isActive()) continue;
                if (statusFilter == "inactive" && v.isActive()) continue;
            }
            if (!cityFilter.empty() && cityFilter != "all" && detail::toLower(v.getCity()).find(cityFilter) == std::string::npos) {
                continue;
            }
            if (!searchQ.empty()) {
                std::string nameLow = detail::toLower(v.getFullName());
                std::string codeLow = detail::toLower(v.getVeteranCode());
                std::string emailLow = detail::toLower(v.getEmail());
                std::string cityLow = detail::toLower(v.getCity() + " " + v.getState());
                std::string idStr = std::to_string(v.getId());
                if (nameLow.find(searchQ) == std::string::npos &&
                    codeLow.find(searchQ) == std::string::npos &&
                    emailLow.find(searchQ) == std::string::npos &&
                    cityLow.find(searchQ) == std::string::npos &&
                    v.getMobile().find(searchQ) == std::string::npos &&
                    idStr != searchQ) {
                    continue;
                }
            }
            filtered.push_back(v);
        }

        std::string sortBy = detail::toLower(req.getQueryParam("sort_by", "id"));
        bool desc = (detail::toLower(req.getQueryParam("order", "asc")) == "desc");

        std::vector<dsa::VeteranSummaryRecord> summaries = detail::buildSortableSummaries(filtered);
        dsa::VeteranSortField field = dsa::VeteranSortField::UserId;
        if (sortBy == "name") field = dsa::VeteranSortField::Name;
        else if (sortBy == "age") field = dsa::VeteranSortField::Age;
        else if (sortBy == "email") field = dsa::VeteranSortField::Email;
        dsa::mergeSortVeterans(summaries, field, desc);

        std::map<int, Veteran> vetById;
        for (size_t i = 0; i < filtered.size(); ++i) vetById[filtered[i].getId()] = filtered[i];

        JsonValue arr = JsonValue::array();
        for (size_t i = 0; i < summaries.size(); ++i) {
            const Veteran& v = vetById[summaries[i].user_id];
            const std::vector<FamilyMember>& fam = familyByVet[v.getId()];
            arr.push_back(detail::veteranToJson(v, &fam));
        }

        JsonValue body = JsonValue::object();
        body["veterans"] = arr;
        body["count"] = static_cast<int64_t>(filtered.size());
        body["sort_algorithm"] = "Merge Sort O(n log n)";
        res.setJson(200, body);
    });

    server.get("/api/veterans/search", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        std::string query = req.getQueryParam("veteran_id");
        if (query.empty()) query = req.getQueryParam("id");
        if (query.empty()) query = req.getQueryParam("q");
        if (query.empty()) {
            detail::sendError(res, 400, "Provide veteran_id, id, or q parameter to search.");
            return;
        }

        bool found = false;
        Veteran vet;
        std::string err;
        int comparisons = 0;
        int totalRecords = 0;

        // If pure integer, run C++ Merge Sort + Binary Search O(log n)
        bool isDigits = !query.empty();
        for (size_t i = 0; i < query.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(query[i]))) { isDigits = false; break; }
        }

        if (isDigits) {
            int numericId = std::atoi(query.c_str());
            dsa::BinarySearchResult bres;
            if (!ctx.veteran_manager.binarySearchById(numericId, bres, totalRecords, err)) {
                detail::sendError(res, 500, err);
                return;
            }
            comparisons = bres.comparisons;
            if (bres.found) {
                ctx.veteran_manager.getVeteranById(numericId, found, vet, err);
            }
        } else {
            std::vector<Veteran> all;
            if (!ctx.veteran_manager.getAllVeterans(all, err)) {
                detail::sendError(res, 500, err);
                return;
            }
            totalRecords = static_cast<int>(all.size());
            ctx.veteran_manager.getVeteranByCodeOrId(query, found, vet, err);
            comparisons = totalRecords;
        }

        JsonValue body = JsonValue::object();
        body["found"] = found;
        body["comparisons"] = comparisons;
        body["total_records"] = totalRecords;
        body["algorithm"] = isDigits ? "Merge Sort O(n log n) + Binary Search O(log n)" : "Veteran Code / Email Lookup";
        if (found) {
            std::vector<FamilyMember> fam;
            ctx.family_manager.getFamilyMembersByVeteranId(vet.getId(), fam, err);
            body["veteran"] = detail::veteranToJson(vet, &fam);
        }
        res.setJson(200, body);
    });

    auto handleGetProfile = [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        std::string key = req.getQueryParam("id");
        if (key.empty()) key = req.getQueryParam("veteran_id");
        if (key.empty()) {
            detail::sendError(res, 400, "Provide veteran id or veteran_code.");
            return;
        }

        bool found = false;
        Veteran vet;
        std::string err;
        if (!ctx.veteran_manager.getVeteranByCodeOrId(key, found, vet, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        if (!found) {
            detail::sendError(res, 404, "Veteran not found.");
            return;
        }

        std::vector<FamilyMember> fam;
        ctx.family_manager.getFamilyMembersByVeteranId(vet.getId(), fam, err);
        res.setJson(200, detail::veteranToJson(vet, &fam));
    };
    server.get("/api/veterans/profile", handleGetProfile);
    server.get("/api/veteran/profile", handleGetProfile);

    auto handleUpdateVeteran = [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        int id = 0;
        bool badId = false;
        if (!payload.getOptionalInt("id", id, badId) || id <= 0) {
            payload.getOptionalInt("veteran_id", id, badId);
        }
        if (id <= 0 || badId) {
            detail::sendError(res, 400, "Valid veteran id is required.");
            return;
        }

        VeteranUpdateInput upd;
        upd.has_full_name = detail::readOptionalStringAllowEmpty(payload, "full_name", upd.full_name);
        upd.has_dob = detail::readOptionalStringAllowEmpty(payload, "date_of_birth", upd.date_of_birth);
        bool badAge = false;
        upd.has_age = payload.getOptionalInt("age", upd.age, badAge);
        if (badAge) {
            detail::sendError(res, 400, "Invalid age integer.");
            return;
        }
        upd.has_gender = detail::readOptionalStringAllowEmpty(payload, "gender", upd.gender);
        upd.has_mobile = detail::readOptionalStringAllowEmpty(payload, "mobile", upd.mobile);
        upd.has_email = detail::readOptionalStringAllowEmpty(payload, "email", upd.email);
        upd.has_blood_group = detail::readOptionalStringAllowEmpty(payload, "blood_group", upd.blood_group);
        upd.has_allergies = detail::readOptionalStringAllowEmpty(payload, "allergies", upd.allergies);
        upd.has_medical_conditions = detail::readOptionalStringAllowEmpty(payload, "medical_conditions", upd.medical_conditions);
        upd.has_medical_instructions = detail::readOptionalStringAllowEmpty(payload, "medical_instructions", upd.medical_instructions);
        upd.has_address = detail::readOptionalStringAllowEmpty(payload, "address", upd.address);
        upd.has_city = detail::readOptionalStringAllowEmpty(payload, "city", upd.city);
        upd.has_state = detail::readOptionalStringAllowEmpty(payload, "state", upd.state);
        upd.has_postal_code = detail::readOptionalStringAllowEmpty(payload, "postal_code", upd.postal_code);

        detail::readOptionalBool(payload, "clear_coordinates", upd.clear_coordinates);
        double lat = 0.0, lng = 0.0;
        if (payload.getRequiredDouble("latitude", lat) && payload.getRequiredDouble("longitude", lng)) {
            upd.has_coordinates = true;
            upd.latitude = lat;
            upd.longitude = lng;
        }
        upd.has_is_active = detail::readOptionalBool(payload, "is_active", upd.is_active);
        upd.has_emergency_consent = detail::readOptionalBool(payload, "emergency_consent", upd.emergency_consent);

        Veteran updated;
        std::string err;
        int status = 400;
        if (!ctx.veteran_manager.updateVeteran(id, upd, updated, err, status)) {
            detail::sendError(res, status, err);
            return;
        }

        std::vector<FamilyMember> fam;
        ctx.family_manager.getFamilyMembersByVeteranId(updated.getId(), fam, err);

        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Veteran record updated safely.";
        body["veteran"] = detail::veteranToJson(updated, &fam);
        res.setJson(200, body);
    };
    server.put("/api/veterans/update", handleUpdateVeteran);
    server.put("/api/veteran/profile", handleUpdateVeteran);

    auto handleDeleteVeteran = [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        int id = 0;
        if (!req.path_param.empty()) {
            id = std::atoi(req.path_param.c_str());
        }
        if (id <= 0 && !req.getQueryParam("id").empty()) {
            id = std::atoi(req.getQueryParam("id").c_str());
        }
        if (id <= 0 && !req.body.empty()) {
            JsonValue payload;
            std::string pErr;
            if (JsonValue::parse(req.body, payload, pErr) && payload.isObject()) {
                bool bad = false;
                if (!payload.getOptionalInt("id", id, bad)) {
                    payload.getOptionalInt("veteran_id", id, bad);
                }
            }
        }
        if (id <= 0) {
            detail::sendError(res, 400, "Valid veteran id is required for deletion.");
            return;
        }

        bool found = false;
        int deletedFam = 0;
        std::string err;
        if (!ctx.veteran_manager.deleteVeteran(id, found, deletedFam, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        if (!found) {
            detail::sendError(res, 404, "Veteran not found.");
            return;
        }

        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Veteran record deleted safely.";
        body["deleted_veteran_id"] = id;
        body["deleted_family_members"] = deletedFam;
        res.setJson(200, body);
    };
    server.del("/api/veterans/delete", handleDeleteVeteran);
    server.post("/api/veterans/delete", handleDeleteVeteran);
    server.addPrefixRoute("DELETE", "/api/veterans/", handleDeleteVeteran);

    // -------------------------------------------------------------------------
    // Family Member Endpoints
    // -------------------------------------------------------------------------
    server.get("/api/family", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        std::string vidStr = req.getQueryParam("veteran_id");
        std::vector<FamilyMember> members;
        std::string err;
        if (!vidStr.empty()) {
            int vid = std::atoi(vidStr.c_str());
            if (!ctx.family_manager.getFamilyMembersByVeteranId(vid, members, err)) {
                detail::sendError(res, 500, err);
                return;
            }
        } else {
            if (!ctx.family_manager.getAllFamilyMembers(members, err)) {
                detail::sendError(res, 500, err);
                return;
            }
        }

        std::vector<Veteran> veterans;
        ctx.veteran_manager.getAllVeterans(veterans, err);
        std::map<int, std::string> vetNames;
        for (size_t i = 0; i < veterans.size(); ++i) {
            vetNames[veterans[i].getId()] = veterans[i].getFullName();
        }

        JsonValue arr = JsonValue::array();
        for (size_t i = 0; i < members.size(); ++i) {
            JsonValue item = detail::familyMemberToJson(members[i]);
            item["veteran_name"] = vetNames.count(members[i].getVeteranId()) ? vetNames[members[i].getVeteranId()] : "Unknown";
            arr.push_back(item);
        }

        JsonValue body = JsonValue::object();
        body["family_members"] = arr;
        body["count"] = static_cast<int64_t>(members.size());
        res.setJson(200, body);
    });

    server.post("/api/family", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        FamilyMemberInput input;
        bool badVid = false;
        if (!payload.getOptionalInt("veteran_id", input.veteran_id, badVid) || input.veteran_id <= 0 || badVid) {
            detail::sendError(res, 400, "Valid veteran_id is required.");
            return;
        }
        payload.getOptionalString("full_name", input.full_name);
        payload.getOptionalString("relationship", input.relationship);
        payload.getOptionalString("mobile", input.mobile);
        payload.getOptionalString("email", input.email);
        detail::readOptionalBool(payload, "is_primary", input.is_primary);

        FamilyMember created;
        std::string err;
        int status = 400;
        if (!ctx.family_manager.addFamilyMember(input, created, err, status)) {
            detail::sendError(res, status, err);
            return;
        }

        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Family member added and linked to veteran.";
        body["family_member"] = detail::familyMemberToJson(created);
        res.setJson(201, body);
    });

    server.put("/api/family/update", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        JsonValue payload;
        if (!detail::parseJsonBody(req, res, payload)) return;

        int id = 0;
        bool badId = false;
        if (!payload.getOptionalInt("id", id, badId) || id <= 0 || badId) {
            detail::sendError(res, 400, "Valid family member id is required.");
            return;
        }

        FamilyMemberInput upd;
        payload.getOptionalString("full_name", upd.full_name);
        payload.getOptionalString("relationship", upd.relationship);
        payload.getOptionalString("mobile", upd.mobile);
        detail::readOptionalStringAllowEmpty(payload, "email", upd.email);
        detail::readOptionalBool(payload, "is_primary", upd.is_primary);

        FamilyMember updated;
        std::string err;
        int status = 400;
        if (!ctx.family_manager.updateFamilyMember(id, upd, updated, err, status)) {
            detail::sendError(res, status, err);
            return;
        }

        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Family member updated.";
        body["family_member"] = detail::familyMemberToJson(updated);
        res.setJson(200, body);
    });

    auto handleDeleteFamily = [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        int id = std::atoi(req.getQueryParam("id").c_str());
        if (id <= 0 && !req.body.empty()) {
            JsonValue payload;
            std::string pErr;
            if (JsonValue::parse(req.body, payload, pErr) && payload.isObject()) {
                bool bad = false;
                payload.getOptionalInt("id", id, bad);
            }
        }
        if (id <= 0) {
            detail::sendError(res, 400, "Valid family member id is required.");
            return;
        }

        bool found = false;
        std::string err;
        if (!ctx.family_manager.deleteFamilyMember(id, found, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        if (!found) {
            detail::sendError(res, 404, "Family member not found.");
            return;
        }

        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["message"] = "Family member removed.";
        res.setJson(200, body);
    };
    server.del("/api/family/delete", handleDeleteFamily);
    server.post("/api/family/delete", handleDeleteFamily);

    // -------------------------------------------------------------------------
    // Dashboard Stats, Charts, Activity, Locations & Emergency History
    // -------------------------------------------------------------------------
    server.get("/api/dashboard/stats", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        DashboardOverviewStats st;
        std::string err;
        if (!ctx.dashboard_manager.computeOverviewStats(st, err)) {
            detail::sendError(res, 500, err);
            return;
        }
        JsonValue body = JsonValue::object();
        body["total_veterans"] = st.total_veterans;
        body["total_family_members"] = st.total_family_members;
        body["active_veterans"] = st.active_veterans;
        body["veterans_with_family"] = st.veterans_with_family;
        body["veterans_with_location"] = st.veterans_with_location;
        body["veterans_with_coordinates"] = st.veterans_with_coordinates;
        body["recent_registrations"] = st.recent_registrations;
        body["emergency_history_count"] = st.emergency_history_count;
        res.setJson(200, body);
    });

    server.get("/api/dashboard/charts", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        DashboardChartsData charts;
        std::string err;
        if (!ctx.dashboard_manager.computeChartsData(charts, err)) {
            detail::sendError(res, 500, err);
            return;
        }

        auto serializeSeries = [](const std::vector<LabelCount>& items) {
            JsonValue arr = JsonValue::array();
            for (size_t i = 0; i < items.size(); ++i) {
                JsonValue p = JsonValue::object();
                p["label"] = items[i].label;
                p["count"] = items[i].count;
                arr.push_back(p);
            }
            return arr;
        };

        JsonValue body = JsonValue::object();
        body["registrations_over_time"] = serializeSeries(charts.registrations_over_time);
        body["blood_group_distribution"] = serializeSeries(charts.blood_group_distribution);
        body["age_group_distribution"] = serializeSeries(charts.age_group_distribution);

        JsonValue famCov = JsonValue::object();
        famCov["with_family"] = charts.with_family_count;
        famCov["without_family"] = charts.without_family_count;
        body["family_contact_coverage"] = famCov;

        body["has_emergency_data"] = charts.has_emergency_data;
        body["emergency_status_summary"] = serializeSeries(charts.emergency_status_summary);
        res.setJson(200, body);
    });

    server.get("/api/dashboard/activity", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        int limit = 15;
        if (!req.getQueryParam("limit").empty()) {
            int parsed = std::atoi(req.getQueryParam("limit").c_str());
            if (parsed > 0 && parsed <= 100) limit = parsed;
        }

        std::vector<ActivityRecord> items;
        std::string err;
        if (!ctx.dashboard_manager.getRecentActivity(limit, items, err)) {
            detail::sendError(res, 500, err);
            return;
        }

        JsonValue arr = JsonValue::array();
        for (size_t i = 0; i < items.size(); ++i) {
            JsonValue o = JsonValue::object();
            o["timestamp"] = items[i].timestamp;
            o["action_type"] = items[i].action_type;
            o["entity_type"] = items[i].entity_type;
            o["entity_id"] = items[i].entity_id;
            o["summary"] = items[i].summary;
            arr.push_back(o);
        }

        JsonValue body = JsonValue::object();
        body["activities"] = arr;
        body["count"] = static_cast<int64_t>(items.size());
        res.setJson(200, body);
    });

    server.get("/api/locations", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        std::vector<VeteranLocationMarker> markers;
        std::string err;
        if (!ctx.dashboard_manager.getVeteranLocations(markers, err)) {
            detail::sendError(res, 500, err);
            return;
        }

        JsonValue arr = JsonValue::array();
        int withCoords = 0;
        for (size_t i = 0; i < markers.size(); ++i) {
            const auto& m = markers[i];
            if (m.has_coordinates) ++withCoords;
            JsonValue o = JsonValue::object();
            o["veteran_id"] = m.veteran_id;
            o["veteran_code"] = m.veteran_code;
            o["full_name"] = m.full_name;
            o["age"] = m.age;
            o["blood_group"] = m.blood_group;
            o["address"] = m.address;
            o["city"] = m.city;
            o["state"] = m.state;
            o["postal_code"] = m.postal_code;
            o["has_coordinates"] = m.has_coordinates;
            if (m.has_coordinates) {
                o["latitude"] = m.latitude;
                o["longitude"] = m.longitude;
            } else {
                o["latitude"] = JsonValue(nullptr);
                o["longitude"] = JsonValue(nullptr);
            }
            o["is_active"] = m.is_active;
            o["family_count"] = m.family_count;
            o["primary_contact_name"] = m.primary_contact_name;
            o["primary_contact_mobile"] = m.primary_contact_mobile;
            arr.push_back(o);
        }

        JsonValue body = JsonValue::object();
        body["locations"] = arr;
        body["total_veterans"] = static_cast<int64_t>(markers.size());
        body["with_coordinates"] = withCoords;
        res.setJson(200, body);
    });

    server.get("/api/emergency/history", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        std::vector<EmergencyHistoryRecord> records;
        std::string err;
        if (!ctx.dashboard_manager.getEmergencyHistory(records, err)) {
            detail::sendError(res, 500, err);
            return;
        }

        JsonValue arr = JsonValue::array();
        for (size_t i = 0; i < records.size(); ++i) {
            const auto& r = records[i];
            JsonValue o = JsonValue::object();
            o["event_id"] = r.event_id;
            o["veteran_id"] = r.veteran_id;
            o["veteran_code"] = r.veteran_code;
            o["veteran_name"] = r.veteran_name;
            o["category"] = r.category;
            o["severity"] = r.severity;
            o["status"] = r.status;
            o["source"] = r.source;
            o["latitude"] = r.latitude;
            o["longitude"] = r.longitude;
            o["timestamp"] = r.timestamp;
            arr.push_back(o);
        }

        JsonValue body = JsonValue::object();
        body["events"] = arr;
        body["count"] = static_cast<int64_t>(records.size());
        res.setJson(200, body);
    });

    // -------------------------------------------------------------------------
    // Phase 2: Veteran Emergency URL & Token Management (Admin-Only)
    // -------------------------------------------------------------------------
    server.addPrefixRoute("GET", "/api/veterans/", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        // Expected path_param: "<id>/emergency-link"
        size_t slash = req.path_param.find('/');
        if (slash == std::string::npos) {
            detail::sendError(res, 404, "Endpoint not found");
            return;
        }
        int vetId = std::atoi(req.path_param.substr(0, slash).c_str());
        std::string sub = req.path_param.substr(slash + 1);
        if (vetId <= 0 || sub != "emergency-link") {
            detail::sendError(res, 404, "Endpoint not found");
            return;
        }

        EmergencyLinkInfo info;
        std::string err;
        int status = 200;
        if (!ctx.emergency_link_manager.getLinkForVeteran(vetId, info, err, status)) {
            detail::sendError(res, status, err);
            return;
        }
        JsonValue body = detail::emergencyLinkToJson(info);
        body["success"] = true;
        res.setJson(200, body);
    });

    server.addPrefixRoute("POST", "/api/veterans/", [&ctx](const HttpRequest& req, HttpResponse& res) {
        crypto::AccessTokenClaims claims;
        if (!detail::authenticateAdmin(ctx, req, res, claims)) return;

        // Expected path_param: "<id>/generate-qr", "<id>/emergency-link", "<id>/regenerate-emergency-link", or "<id>/revoke-emergency-link"
        size_t slash = req.path_param.find('/');
        if (slash == std::string::npos) {
            detail::sendError(res, 404, "Endpoint not found");
            return;
        }
        int vetId = std::atoi(req.path_param.substr(0, slash).c_str());
        std::string sub = req.path_param.substr(slash + 1);
        if (vetId <= 0) {
            detail::sendError(res, 400, "Invalid veteran id.");
            return;
        }

        std::string pcIp;
        if (!req.body.empty()) {
            JsonValue payload;
            std::string pErr;
            if (JsonValue::parse(req.body, payload, pErr) && payload.isObject()) {
                detail::readOptionalStringAllowEmpty(payload, "pc_ip", pcIp);
            }
        }

        EmergencyLinkInfo info;
        std::string err;
        int status = 200;
        if (sub == "generate-qr" || sub == "emergency-link") {
            if (!ctx.emergency_link_manager.generateOrUpdateQrLink(vetId, pcIp, info, err, status)) {
                detail::sendError(res, status, err);
                return;
            }
            JsonValue body = detail::emergencyLinkToJson(info);
            body["success"] = true;
            body["message"] = "Emergency QR link ready.";
            res.setJson(200, body);
            return;
        }
        if (sub == "regenerate-emergency-link") {
            if (!ctx.emergency_link_manager.regenerateLinkForVeteran(vetId, pcIp, info, err, status)) {
                detail::sendError(res, status, err);
                return;
            }
            JsonValue body = detail::emergencyLinkToJson(info);
            body["success"] = true;
            body["message"] = "Previous emergency link revoked and new link generated.";
            res.setJson(200, body);
            return;
        }
        if (sub == "revoke-emergency-link") {
            if (!ctx.emergency_link_manager.revokeLinkForVeteran(vetId, info, err, status)) {
                detail::sendError(res, status, err);
                return;
            }
            JsonValue body = detail::emergencyLinkToJson(info);
            body["success"] = true;
            body["message"] = "Emergency link revoked successfully.";
            res.setJson(200, body);
            return;
        }
        detail::sendError(res, 404, "Endpoint not found");
    });

    // -------------------------------------------------------------------------
    // Phase 2: Public Emergency Profile Route (No Login Required, Rate-Limited)
    // -------------------------------------------------------------------------
    server.addPrefixRoute("GET", "/emergency/", [&ctx, &server](const HttpRequest& req, HttpResponse& res) {
        if (!detail::checkEmergencyRateLimit(ctx, req, res)) return;
        res.headers["Cache-Control"] = "no-store";
        res.headers["Referrer-Policy"] = "no-referrer";
        if (!server.serveStaticPath("/emergency_profile.html", res)) {
            res.setText(500, "Emergency profile view template not found.");
        }
    });

    server.addPrefixRoute("GET", "/api/emergency/", [&ctx](const HttpRequest& req, HttpResponse& res) {
        if (!detail::checkEmergencyRateLimit(ctx, req, res)) return;
        res.headers["Cache-Control"] = "no-store";
        res.headers["Referrer-Policy"] = "no-referrer";

        std::string token = req.path_param;
        if (!token.empty() && token.back() == '/') {
            token.pop_back();
        }
        PublicEmergencyProfileData profile;
        std::string err, code;
        int status = 200;
        if (!ctx.emergency_link_manager.resolveEmergencyProfile(token, profile, err, code, status)) {
            detail::sendError(res, status, err, code);
            return;
        }

        JsonValue body = JsonValue::object();
        body["success"] = true;
        body["emergency_profile"] = detail::publicEmergencyProfileToJson(profile);
        res.setJson(200, body);
    });
}

} // namespace vridhamitra

#endif // VRIDHAMITRA_API_ROUTES_HPP
