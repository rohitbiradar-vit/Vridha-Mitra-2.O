#ifndef VRIDHAMITRA_API_ROUTES_HPP
#define VRIDHAMITRA_API_ROUTES_HPP

#include <iostream>
#include <string>

#include "database.hpp"
#include "http_server.hpp"
#include "json.hpp"

namespace vridhamitra {

inline void sendError(HttpResponse& res, int status, const std::string& detail) {
    JsonValue obj = JsonValue::object();
    obj["detail"] = detail;
    res.setJson(status, obj);
}

inline void registerApiRoutes(HttpServer& server, IDatabase& db) {
    // Health check endpoint
    server.get("/api/health", [](const HttpRequest&, HttpResponse& res) {
        JsonValue body = JsonValue::object();
        body["status"] = "ok";
        body["backend"] = "VridhaMitra C++ Server";
        res.setJson(200, body);
    });

    // POST /api/register
    server.post("/api/register", [&db](const HttpRequest& req, HttpResponse& res) {
        JsonValue payload;
        std::string parseErr;
        if (!JsonValue::parse(req.body, payload, parseErr) || !payload.isObject()) {
            sendError(res, 400, "Invalid JSON payload: " + parseErr);
            return;
        }

        RegisterInput input;
        if (!payload.getRequiredString("first_name", input.first_name) ||
            !payload.getRequiredString("last_name", input.last_name) ||
            !payload.getRequiredString("username", input.username) ||
            !payload.getRequiredString("password", input.password) ||
            !payload.getRequiredString("mobile", input.mobile) ||
            !payload.getRequiredString("role", input.role)) {
            sendError(res, 400, "Missing required registration fields");
            return;
        }

        bool invalidAge = false;
        input.has_age = payload.getOptionalInt("age", input.age, invalidAge);
        if (invalidAge) {
            sendError(res, 400, "Invalid integer value for age");
            return;
        }

        input.has_gender = payload.getOptionalString("gender", input.gender);
        input.has_blood_group = payload.getOptionalString("blood_group", input.blood_group);
        input.has_emergency_contact = payload.getOptionalString("emergency_contact", input.emergency_contact);
        input.has_aadhaar = payload.getOptionalString("aadhaar", input.aadhaar);

        std::string dbErr;
        if (!db.registerUser(input, dbErr)) {
            sendError(res, 500, dbErr);
            return;
        }

        JsonValue ok = JsonValue::object();
        ok["success"] = true;
        ok["message"] = "Registration successful!";
        res.setJson(200, ok);
    });

    // POST /api/login
    server.post("/api/login", [&db](const HttpRequest& req, HttpResponse& res) {
        JsonValue payload;
        std::string parseErr;
        if (!JsonValue::parse(req.body, payload, parseErr) || !payload.isObject()) {
            sendError(res, 400, "Invalid JSON payload: " + parseErr);
            return;
        }

        std::string username;
        std::string password;
        if (!payload.getRequiredString("username", username) ||
            !payload.getRequiredString("password", password)) {
            sendError(res, 400, "Missing username or password");
            return;
        }

        bool authenticated = false;
        UserProfile profile;
        std::string dbErr;
        if (!db.loginUser(username, password, authenticated, profile, dbErr)) {
            sendError(res, 500, dbErr);
            return;
        }

        if (!authenticated) {
            sendError(res, 401, "Invalid credentials");
            return;
        }

        JsonValue ok = JsonValue::object();
        ok["message"] = "Login successful";
        ok["first_name"] = profile.first_name;
        ok["last_name"] = profile.last_name;
        ok["role"] = profile.role;
        ok["mobile"] = profile.mobile;
        res.setJson(200, ok);
    });

    // POST /api/nfc/sos
    server.post("/api/nfc/sos", [&db](const HttpRequest& req, HttpResponse& res) {
        JsonValue payload;
        std::string parseErr;
        if (!JsonValue::parse(req.body, payload, parseErr) || !payload.isObject()) {
            sendError(res, 400, "Invalid JSON payload: " + parseErr);
            return;
        }

        std::string email;
        double lat = 0.0;
        double lng = 0.0;
        if (!payload.getRequiredString("id", email) ||
            !payload.getRequiredDouble("lat", lat) ||
            !payload.getRequiredDouble("lng", lng)) {
            sendError(res, 400, "Missing required SOS fields (id, lat, lng)");
            return;
        }

        bool veteranFound = false;
        std::string dbErr;
        if (!db.triggerSos(email, lat, lng, veteranFound, dbErr)) {
            sendError(res, 500, dbErr);
            return;
        }

        if (!veteranFound) {
            sendError(res, 404, "Veteran not found");
            return;
        }

        JsonValue ok = JsonValue::object();
        ok["success"] = true;
        res.setJson(200, ok);
    });

    // GET /api/dashboard/status?email=...
    server.get("/api/dashboard/status", [&db](const HttpRequest& req, HttpResponse& res) {
        std::string email = req.getQueryParam("email");
        if (email.empty()) {
            sendError(res, 400, "Missing required query parameter: email");
            return;
        }

        DashboardAlert alert;
        std::string dbErr;
        if (!db.getDashboardStatus(email, alert, dbErr)) {
            sendError(res, 500, dbErr);
            return;
        }

        JsonValue body = JsonValue::object();
        if (alert.found) {
            body["latest_scan_time"] = alert.latest_scan_time;
            body["latest_scan_name"] = alert.first_name + " " + alert.last_name +
                                       " (Blood: " + alert.blood_group + ")";
            body["is_sos"] = true;
            body["lat"] = alert.lat;
            body["lng"] = alert.lng;
        } else {
            body["is_sos"] = false;
            body["lat"] = 20.0059;
            body["lng"] = 73.7602;
        }
        res.setJson(200, body);
    });

    // POST /api/nfc/resolve
    server.post("/api/nfc/resolve", [&db](const HttpRequest& req, HttpResponse& res) {
        JsonValue payload;
        std::string parseErr;
        if (!JsonValue::parse(req.body, payload, parseErr) || !payload.isObject()) {
            sendError(res, 400, "Invalid JSON payload: " + parseErr);
            return;
        }

        std::string email;
        if (!payload.getRequiredString("id", email) || email.empty()) {
            sendError(res, 400, "Missing required field: id");
            return;
        }

        std::string dbErr;
        if (!db.resolveSos(email, dbErr)) {
            sendError(res, 500, dbErr);
            return;
        }

        JsonValue ok = JsonValue::object();
        ok["success"] = true;
        ok["message"] = "Emergency Resolved";
        res.setJson(200, ok);
    });
}

} // namespace vridhamitra

#endif // VRIDHAMITRA_API_ROUTES_HPP
