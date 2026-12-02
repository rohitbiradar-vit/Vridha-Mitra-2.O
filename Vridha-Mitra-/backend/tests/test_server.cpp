#define VRIDHAMITRA_NO_MYSQL

#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "api_routes.hpp"
#include "database.hpp"
#include "http_server.hpp"
#include "json.hpp"

namespace {

using namespace vridhamitra;

struct MockUserRecord {
    int id = 0;
    std::string first_name;
    std::string last_name;
    std::string email;
    std::string mobile;
    std::string password;
    std::string role;
    std::string blood_group;
};

struct MockSosRecord {
    int veteran_id = 0;
    double lat = 0.0;
    double lng = 0.0;
    std::string status;
    std::string scanned_at;
};

class MockDatabase : public IDatabase {
public:
    bool testConnection(std::string&) override { return true; }

    bool registerUser(const RegisterInput& input, std::string& error) override {
        if (users_by_email_.find(input.username) != users_by_email_.end()) {
            error = "Duplicate entry for key 'users.email'";
            return false;
        }
        MockUserRecord u;
        u.id = ++next_id_;
        u.first_name = input.first_name;
        u.last_name = input.last_name;
        u.email = input.username;
        u.mobile = input.mobile;
        u.password = input.password;
        u.role = input.role;
        std::transform(u.role.begin(), u.role.end(), u.role.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        u.blood_group = input.has_blood_group ? input.blood_group : "Unknown";
        users_by_email_[u.email] = u;
        return true;
    }

    bool loginUser(const std::string& email,
                   const std::string& password,
                   bool& authenticated,
                   UserProfile& profile,
                   std::string&) override {
        authenticated = false;
        auto it = users_by_email_.find(email);
        if (it == users_by_email_.end() || it->second.password != password) {
            return true;
        }
        authenticated = true;
        profile.first_name = it->second.first_name;
        profile.last_name = it->second.last_name;
        profile.email = it->second.email;
        profile.role = it->second.role;
        profile.mobile = it->second.mobile;
        return true;
    }

    bool triggerSos(const std::string& email,
                    double lat,
                    double lng,
                    bool& veteranFound,
                    std::string&) override {
        auto it = users_by_email_.find(email);
        if (it == users_by_email_.end()) {
            veteranFound = false;
            return true;
        }
        veteranFound = true;
        int vid = it->second.id;
        for (auto& log : sos_logs_) {
            if (log.veteran_id == vid && log.status == "active") {
                log.status = "resolved";
            }
        }
        MockSosRecord rec;
        rec.veteran_id = vid;
        rec.lat = lat;
        rec.lng = lng;
        rec.status = "active";
        rec.scanned_at = "2026-11-18 19:30:00";
        sos_logs_.push_back(rec);
        return true;
    }

    bool getDashboardStatus(const std::string& email,
                            DashboardAlert& alert,
                            std::string&) override {
        alert = DashboardAlert{};
        auto it = users_by_email_.find(email);
        if (it == users_by_email_.end()) return true;
        int vid = it->second.id;
        for (auto rit = sos_logs_.rbegin(); rit != sos_logs_.rend(); ++rit) {
            if (rit->veteran_id == vid && rit->status == "active") {
                alert.found = true;
                alert.first_name = it->second.first_name;
                alert.last_name = it->second.last_name;
                alert.blood_group = it->second.blood_group;
                alert.lat = rit->lat;
                alert.lng = rit->lng;
                alert.latest_scan_time = rit->scanned_at;
                return true;
            }
        }
        return true;
    }

    bool resolveSos(const std::string& email, std::string&) override {
        auto it = users_by_email_.find(email);
        if (it == users_by_email_.end()) return true;
        int vid = it->second.id;
        for (auto& log : sos_logs_) {
            if (log.veteran_id == vid && log.status == "active") {
                log.status = "resolved";
            }
        }
        return true;
    }

private:
    int next_id_ = 0;
    std::unordered_map<std::string, MockUserRecord> users_by_email_;
    std::vector<MockSosRecord> sos_logs_;
};

struct RawHttpReply {
    int status = 0;
    std::string headers;
    std::string body;
};

RawHttpReply sendHttpRequest(int port,
                             const std::string& method,
                             const std::string& target,
                             const std::string& body = "") {
    RawHttpReply reply;
    SocketHandle sock = ::socket(AF_INET, SOCK_STREAM, 0);
    assert(sock != kInvalidSocket);

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    addr.sin_addr.s_addr = ::inet_addr("127.0.0.1");

    int connRes = ::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    assert(connRes == 0);

    std::ostringstream req;
    req << method << " " << target << " HTTP/1.1\r\n"
        << "Host: 127.0.0.1:" << port << "\r\n"
        << "Content-Type: application/json\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Connection: close\r\n\r\n"
        << body;
    std::string reqStr = req.str();
    size_t sent = 0;
    while (sent < reqStr.size()) {
        int n = static_cast<int>(::send(sock, reqStr.data() + sent, static_cast<int>(reqStr.size() - sent), 0));
        assert(n > 0);
        sent += static_cast<size_t>(n);
    }

    std::string raw;
    char buf[4096];
    int n = 0;
    while ((n = static_cast<int>(::recv(sock, buf, sizeof(buf), 0))) > 0) {
        raw.append(buf, static_cast<size_t>(n));
    }

#ifdef _WIN32
    ::closesocket(sock);
#else
    ::close(sock);
#endif

    size_t sep = raw.find("\r\n\r\n");
    assert(sep != std::string::npos);
    reply.headers = raw.substr(0, sep);
    reply.body = raw.substr(sep + 4);

    std::istringstream iss(reply.headers);
    std::string httpVer;
    iss >> httpVer >> reply.status;
    return reply;
}

#ifdef _WIN32
unsigned __stdcall serverThreadProc(void* arg) {
    HttpServer* srv = static_cast<HttpServer*>(arg);
    srv->serveLoop();
    return 0;
}
#endif

} // namespace

int main(int argc, char** argv) {
    std::string staticDir = (argc > 1) ? argv[1] : ".";

    MockDatabase db;
    HttpServer server;
    server.setStaticDir(staticDir);
    registerApiRoutes(server, db);

    std::string err;
    if (!server.bindAndListen("127.0.0.1", 0, err)) {
        std::cerr << "Failed to start test server: " << err << std::endl;
        return 1;
    }
    int port = server.boundPort();

#ifdef _WIN32
    uintptr_t threadHandle = _beginthreadex(nullptr, 0, &serverThreadProc, &server, 0, nullptr);
    assert(threadHandle != 0);
#else
    std::thread serverThread([&server]() { server.serveLoop(); });
#endif

    // 1. Health check
    {
        auto r = sendHttpRequest(port, "GET", "/api/health");
        assert(r.status == 200);
        JsonValue j;
        std::string parseErr;
        assert(JsonValue::parse(r.body, j, parseErr));
        assert(j["status"].asString() == "ok");
        std::cout << "[PASS] GET /api/health" << std::endl;
    }

    // 2. CORS preflight
    {
        auto r = sendHttpRequest(port, "OPTIONS", "/api/login");
        assert(r.status == 204);
        assert(r.headers.find("Access-Control-Allow-Origin: *") != std::string::npos);
        std::cout << "[PASS] OPTIONS /api/login (CORS)" << std::endl;
    }

    // 3. Register veteran (with string age "74" matching auth.js)
    {
        std::string payload =
            "{\"first_name\":\"Ramesh\",\"last_name\":\"Sharma\","
            "\"username\":\"ramesh@example.com\",\"mobile\":\"9876543210\","
            "\"password\":\"secret123\",\"role\":\"veteran\",\"age\":\"74\","
            "\"gender\":\"Male\",\"blood_group\":\"B+\","
            "\"emergency_contact\":\"9123456789\",\"aadhaar\":null}";
        auto r = sendHttpRequest(port, "POST", "/api/register", payload);
        assert(r.status == 200);
        JsonValue j;
        std::string parseErr;
        assert(JsonValue::parse(r.body, j, parseErr));
        assert(j["success"].asBool() == true);
        std::cout << "[PASS] POST /api/register (with string age coercion & null aadhaar)" << std::endl;
    }

    // 4. Duplicate registration fails
    {
        std::string payload =
            "{\"first_name\":\"Ramesh\",\"last_name\":\"Sharma\","
            "\"username\":\"ramesh@example.com\",\"mobile\":\"9876543210\","
            "\"password\":\"secret123\",\"role\":\"veteran\"}";
        auto r = sendHttpRequest(port, "POST", "/api/register", payload);
        assert(r.status == 500);
        std::cout << "[PASS] POST /api/register duplicate rejected" << std::endl;
    }

    // 5. Login failure (401)
    {
        auto r = sendHttpRequest(port, "POST", "/api/login",
                                 "{\"username\":\"ramesh@example.com\",\"password\":\"wrong\"}");
        assert(r.status == 401);
        std::cout << "[PASS] POST /api/login invalid credentials -> 401" << std::endl;
    }

    // 6. Login success (200)
    {
        auto r = sendHttpRequest(port, "POST", "/api/login",
                                 "{\"username\":\"ramesh@example.com\",\"password\":\"secret123\"}");
        assert(r.status == 200);
        JsonValue j;
        std::string parseErr;
        assert(JsonValue::parse(r.body, j, parseErr));
        assert(j["first_name"].asString() == "Ramesh");
        assert(j["last_name"].asString() == "Sharma");
        assert(j["role"].asString() == "veteran");
        assert(j["mobile"].asString() == "9876543210");
        std::cout << "[PASS] POST /api/login valid credentials -> 200" << std::endl;
    }

    // 7. Dashboard status (All Clear) with percent-encoded email
    {
        auto r = sendHttpRequest(port, "GET", "/api/dashboard/status?email=ramesh%40example.com");
        assert(r.status == 200);
        JsonValue j;
        std::string parseErr;
        assert(JsonValue::parse(r.body, j, parseErr));
        assert(j["is_sos"].asBool() == false);
        assert(std::fabs(j["lat"].asDouble() - 20.0059) < 0.0001);
        std::cout << "[PASS] GET /api/dashboard/status (ALL CLEAR)" << std::endl;
    }

    // 8. SOS for unknown veteran -> 404
    {
        auto r = sendHttpRequest(port, "POST", "/api/nfc/sos",
                                 "{\"id\":\"unknown@example.com\",\"lat\":18.4636,\"lng\":73.8682}");
        assert(r.status == 404);
        std::cout << "[PASS] POST /api/nfc/sos unknown veteran -> 404" << std::endl;
    }

    // 9. Trigger SOS -> 200
    {
        auto r = sendHttpRequest(port, "POST", "/api/nfc/sos",
                                 "{\"id\":\"ramesh@example.com\",\"lat\":18.4636,\"lng\":73.8682}");
        assert(r.status == 200);
        JsonValue j;
        std::string parseErr;
        assert(JsonValue::parse(r.body, j, parseErr));
        assert(j["success"].asBool() == true);
        std::cout << "[PASS] POST /api/nfc/sos active alert triggered" << std::endl;
    }

    // 10. Dashboard status (Active SOS)
    {
        auto r = sendHttpRequest(port, "GET", "/api/dashboard/status?email=ramesh@example.com");
        assert(r.status == 200);
        JsonValue j;
        std::string parseErr;
        assert(JsonValue::parse(r.body, j, parseErr));
        assert(j["is_sos"].asBool() == true);
        assert(j["latest_scan_name"].asString() == "Ramesh Sharma (Blood: B+)");
        assert(j["latest_scan_time"].asString() == "2026-11-18 19:30:00");
        assert(std::fabs(j["lat"].asDouble() - 18.4636) < 0.0001);
        assert(std::fabs(j["lng"].asDouble() - 73.8682) < 0.0001);
        std::cout << "[PASS] GET /api/dashboard/status (EMERGENCY ALERT)" << std::endl;
    }

    // 11. Resolve SOS -> 200
    {
        auto r = sendHttpRequest(port, "POST", "/api/nfc/resolve",
                                 "{\"id\":\"ramesh@example.com\"}");
        assert(r.status == 200);
        JsonValue j;
        std::string parseErr;
        assert(JsonValue::parse(r.body, j, parseErr));
        assert(j["success"].asBool() == true);
        assert(j["message"].asString() == "Emergency Resolved");
        std::cout << "[PASS] POST /api/nfc/resolve" << std::endl;
    }

    // 12. Dashboard status returns to All Clear
    {
        auto r = sendHttpRequest(port, "GET", "/api/dashboard/status?email=ramesh@example.com");
        assert(r.status == 200);
        JsonValue j;
        std::string parseErr;
        assert(JsonValue::parse(r.body, j, parseErr));
        assert(j["is_sos"].asBool() == false);
        std::cout << "[PASS] GET /api/dashboard/status (resolved -> ALL CLEAR)" << std::endl;
    }

    // 13. Static HTML serving & traversal protection
    {
        auto r = sendHttpRequest(port, "GET", "/login.html");
        assert(r.status == 200);
        assert(r.headers.find("text/html") != std::string::npos);
        assert(r.body.find("loginForm") != std::string::npos);

        auto blocked = sendHttpRequest(port, "GET", "/backend/src/main.cpp");
        assert(blocked.status == 404);
        std::cout << "[PASS] Static file serving & /backend protection" << std::endl;
    }

    server.stop();
#ifdef _WIN32
    WaitForSingleObject(reinterpret_cast<HANDLE>(threadHandle), 2000);
    CloseHandle(reinterpret_cast<HANDLE>(threadHandle));
#else
    if (serverThread.joinable()) serverThread.join();
#endif

    std::cout << "\nALL 13 INTEGRATION TESTS PASSED!" << std::endl;
    return 0;
}
