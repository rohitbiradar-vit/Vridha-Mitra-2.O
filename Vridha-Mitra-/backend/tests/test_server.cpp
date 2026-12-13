#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
  #include <process.h>
#else
  #include <thread>
  #include <unistd.h>
#endif

#include "api_routes.hpp"
#include "auth_manager.hpp"
#include "crypto.hpp"
#include "dashboard_manager.hpp"
#include "dsa/algorithms.hpp"
#include "emergency_link_manager.hpp"
#include "family_manager.hpp"
#include "file_manager.hpp"
#include "http_server.hpp"
#include "json.hpp"
#include "token_manager.hpp"
#include "veteran_manager.hpp"

namespace {

using namespace vridhamitra;

struct RawHttpReply {
    int status = 0;
    std::string headers;
    std::string body;
};

RawHttpReply sendHttp(int port,
                      const std::string& method,
                      const std::string& target,
                      const std::string& body = "",
                      const std::string& bearerToken = "") {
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
        << "Content-Type: application/json\r\n";
    if (!bearerToken.empty()) {
        req << "Authorization: Bearer " << bearerToken << "\r\n";
    }
    req << "Content-Length: " << body.size() << "\r\n"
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

JsonValue parseJsonOrDie(const std::string& raw) {
    JsonValue j;
    std::string err;
    if (!JsonValue::parse(raw, j, err)) {
        std::cerr << "JSON parse failed: " << err << "\nBody: " << raw << std::endl;
        assert(false);
    }
    return j;
}

#ifdef _WIN32
unsigned __stdcall serverThreadProc(void* arg) {
    static_cast<HttpServer*>(arg)->serveLoop();
    return 0;
}
#endif

void removeTestDirFiles(const std::string& dir) {
    const char* files[] = {
        "veterans.txt", "veterans.txt.tmp",
        "family_members.txt", "family_members.txt.tmp",
        "admin.txt", "admin.txt.tmp",
        "emergency_history.txt",
        "emergency_tokens.txt", "emergency_tokens.txt.tmp",
        "application_settings.txt", "application_settings.txt.tmp",
        "activity_log.txt"
    };
    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
        std::string p = dir + "/" + files[i];
        std::remove(p.c_str());
    }
}

void testMissingAndInvalidFiles(const std::string& testDataDir) {
    std::cout << "[TEST 1] Missing & Invalid File Handling..." << std::endl;
    removeTestDirFiles(testDataDir);

    FileManager fm(testDataDir);
    std::vector<Veteran> vets;
    int invalid = 0;
    std::string err;
    // Missing file should return empty cleanly without failing
    assert(fm.loadVeterans(vets, invalid, err) && vets.empty() && invalid == 0);

    // Initialize files and inject a corrupt record line + valid record line
    assert(fm.initializeStorage(err));
    {
        std::ofstream ofs((testDataDir + "/veterans.txt").c_str(), std::ios::app);
        ofs << "corrupt|line|without|enough|fields\n";
        ofs << "not_an_id|VM-BAD|Bad|1950-01-01|76|Male|9999999999|b@x.com|O+|None|None||Addr|Pune|MH|411001|0|0|0|1|2026-12-13|2026-12-13\n";
        ofs.flush();
    }
    assert(fm.loadVeterans(vets, invalid, err));
    assert(vets.empty());
    assert(invalid == 2);
    removeTestDirFiles(testDataDir);
    std::cout << "[PASS] Missing and malformed file records handled safely." << std::endl;
}

} // namespace

int main(int argc, char** argv) {
    std::string staticDir = (argc > 1) ? argv[1] : ".";
    std::string testDataDir = staticDir + "/data_test_phase1";
    removeTestDirFiles(testDataDir);

    // 1. Missing & invalid file handling
    testMissingAndInvalidFiles(testDataDir);

    // 2. Start Server Session #1
    std::cout << "[TEST 2] Booting Server Instance #1 (Zero MySQL)..." << std::endl;
    std::string adminToken;
    int vet1Id = 0;
    int vet2Id = 0;
    std::string vet1Token;
    std::string vet2Token;

    {
        FileManager fm(testDataDir);
        std::string initErr;
        assert(fm.initializeStorage(initErr));
        VeteranManager vm(fm);
        FamilyManager fam(fm);
        AuthenticationManager auth(fm, "phase1-test-secret-key", 3600);
        DashboardManager dash(fm, vm, fam);
        TokenManager tm("phase1-test-secret-key");
        EmergencyLinkManager elm(fm, tm, vm, fam, "https://vridhamitra.test");

        ServerContext ctx(fm, vm, fam, auth, dash, elm, "");
        HttpServer server;
        server.setStaticDir(staticDir);
        registerApiRoutes(server, ctx);

        std::string bindErr;
        assert(server.bindAndListen("127.0.0.1", 0, bindErr));
        int port = server.boundPort();

#ifdef _WIN32
        uintptr_t th = _beginthreadex(nullptr, 0, &serverThreadProc, &server, 0, nullptr);
        assert(th != 0);
#else
        std::thread th([&server]() { server.serveLoop(); });
#endif

        // Health & Public Config (No MySQL, Google Maps key empty check)
        auto h = sendHttp(port, "GET", "/api/health");
        assert(h.status == 200);
        auto hj = parseJsonOrDie(h.body);
        assert(hj["mysql_required"].asBool() == false);

        auto cfg = sendHttp(port, "GET", "/api/public/config");
        assert(cfg.status == 200);
        assert(parseJsonOrDie(cfg.body)["google_maps_configured"].asBool() == false);

        // Verify data/ directory is blocked from static download
        auto priv = sendHttp(port, "GET", "/data/admin.txt");
        assert(priv.status == 404);

        // Verify frontend files are served statically
        auto idx = sendHttp(port, "GET", "/index.html");
        assert(idx.status == 200 && idx.body.find("VridhaMitra") != std::string::npos);

        // Admin setup + verify password is NOT plaintext in admin.txt
        auto st0 = sendHttp(port, "GET", "/api/auth/setup-status");
        assert(parseJsonOrDie(st0.body)["needs_setup"].asBool() == true);

        auto setupR = sendHttp(port, "POST", "/api/auth/setup",
                               "{\"full_name\":\"Dr. Ananya\",\"email\":\"admin@vm.in\",\"mobile\":\"9876543210\",\"password\":\"secret123\"}");
        assert(setupR.status == 201);

        // Ensure plaintext password does not exist in admin.txt
        {
            std::ifstream admIfs((testDataDir + "/admin.txt").c_str());
            std::string content((std::istreambuf_iterator<char>(admIfs)), std::istreambuf_iterator<char>());
            assert(content.find("secret123") == std::string::npos);
            assert(content.find("$pbkdf2-sha256$") != std::string::npos);
        }

        // Protected route without token must return 401
        assert(sendHttp(port, "GET", "/api/veterans").status == 401);

        // Login
        auto loginR = sendHttp(port, "POST", "/api/login", "{\"username\":\"admin@vm.in\",\"password\":\"secret123\"}");
        assert(loginR.status == 200);
        adminToken = parseJsonOrDie(loginR.body)["access_token"].asString();
        assert(!adminToken.empty());

        // Register Veteran 1 with 2 family members & coordinates
        auto reg1 = sendHttp(port, "POST", "/api/veterans",
                             "{\"full_name\":\"Ramesh Kulkarni\",\"date_of_birth\":\"1950-05-15\",\"gender\":\"Male\","
                             "\"mobile\":\"9822001122\",\"email\":\"ramesh@example.com\",\"blood_group\":\"B+\","
                             "\"allergies\":\"Penicillin\",\"medical_conditions\":\"Hypertension\","
                             "\"medical_instructions\":\"Daily morning tablet\",\"address\":\"12 MG Road\","
                             "\"city\":\"Pune\",\"state\":\"Maharashtra\",\"postal_code\":\"411001\","
                             "\"latitude\":18.5204,\"longitude\":73.8567,"
                             "\"family_members\":[{\"full_name\":\"Suresh Kulkarni\",\"relationship\":\"Son\",\"mobile\":\"9822001199\",\"is_primary\":true},"
                             "{\"full_name\":\"Meera Kulkarni\",\"relationship\":\"Daughter\",\"mobile\":\"9822001188\",\"is_primary\":false}]}",
                             adminToken);
        assert(reg1.status == 201);
        auto r1j = parseJsonOrDie(reg1.body);
        vet1Id = static_cast<int>(r1j["veteran"]["id"].asInt());
        assert(r1j["veteran"]["veteran_code"].asString() == "VM-0001");
        assert(r1j["veteran"]["family_count"].asInt() == 2);
        assert(r1j["emergency_link"]["status"].asString() == "active");
        std::string url1 = r1j["emergency_link"]["emergency_url"].asString();
        assert(url1.find("https://vridhamitra.test/emergency/") == 0);
        vet1Token = url1.substr(std::string("https://vridhamitra.test/emergency/").size());
        assert(vet1Token.size() >= 24);

        // Verify raw token is NOT stored in plaintext inside emergency_tokens.txt
        {
            std::ifstream tokIfs((testDataDir + "/emergency_tokens.txt").c_str());
            std::string tokFile((std::istreambuf_iterator<char>(tokIfs)), std::istreambuf_iterator<char>());
            assert(tokFile.find(vet1Token) == std::string::npos);
        }

        // Duplicate Veteran ID / Email prevention
        auto dupCode = sendHttp(port, "POST", "/api/veterans",
                                "{\"veteran_code\":\"VM-0001\",\"full_name\":\"Dup\",\"age\":70,\"mobile\":\"9822003344\",\"address\":\"A\",\"city\":\"Pune\",\"state\":\"MH\"}",
                                adminToken);
        assert(dupCode.status == 409);

        // Register Veteran 2 without coordinates (graceful missing coordinates test)
        auto reg2 = sendHttp(port, "POST", "/api/veterans",
                             "{\"full_name\":\"Savitri Deshmukh\",\"age\":78,\"gender\":\"Female\","
                             "\"mobile\":\"9822004455\",\"email\":\"savitri@example.com\",\"blood_group\":\"O+\","
                             "\"address\":\"45 FC Road\",\"city\":\"Pune\",\"state\":\"Maharashtra\"}",
                             adminToken);
        assert(reg2.status == 201);
        auto r2j = parseJsonOrDie(reg2.body);
        vet2Id = static_cast<int>(r2j["veteran"]["id"].asInt());
        std::string url2 = r2j["emergency_link"]["emergency_url"].asString();
        vet2Token = url2.substr(std::string("https://vridhamitra.test/emergency/").size());
        assert(vet1Token != vet2Token);

        // Add another family member directly via /api/family
        auto addFam = sendHttp(port, "POST", "/api/family",
                               "{\"veteran_id\":" + std::to_string(vet2Id) + ",\"full_name\":\"Amit Deshmukh\",\"relationship\":\"Son\",\"mobile\":\"9822005566\",\"is_primary\":true}",
                               adminToken);
        assert(addFam.status == 201);

        server.stop();
#ifdef _WIN32
        WaitForSingleObject(reinterpret_cast<HANDLE>(th), 3000);
        CloseHandle(reinterpret_cast<HANDLE>(th));
#else
        th.join();
#endif
    }
    std::cout << "[PASS] Registration, PBKDF2 hashing, duplicate prevention & family linking passed." << std::endl;

    // 3. Restart Server Instance #2 on SAME data directory -> Verify persistence!
    std::cout << "[TEST 3] Restarting Server Instance #2 to verify file persistence..." << std::endl;
    {
        FileManager fm(testDataDir);
        VeteranManager vm(fm);
        FamilyManager fam(fm);
        AuthenticationManager auth(fm, "phase1-test-secret-key", 3600);
        DashboardManager dash(fm, vm, fam);
        TokenManager tm("phase1-test-secret-key");
        EmergencyLinkManager elm(fm, tm, vm, fam, "https://vridhamitra.test");

        ServerContext ctx(fm, vm, fam, auth, dash, elm, "DEMO_TEST_KEY_NOT_REAL");
        HttpServer server;
        server.setStaticDir(staticDir);
        registerApiRoutes(server, ctx);

        std::string bindErr;
        assert(server.bindAndListen("127.0.0.1", 0, bindErr));
        int port = server.boundPort();

#ifdef _WIN32
        uintptr_t th = _beginthreadex(nullptr, 0, &serverThreadProc, &server, 0, nullptr);
        assert(th != 0);
#else
        std::thread th([&server]() { server.serveLoop(); });
#endif

        // Re-login after restart
        auto loginR = sendHttp(port, "POST", "/api/login", "{\"username\":\"admin@vm.in\",\"password\":\"secret123\"}");
        assert(loginR.status == 200);
        adminToken = parseJsonOrDie(loginR.body)["access_token"].asString();

        // Confirm veterans persisted across restart
        auto listR = sendHttp(port, "GET", "/api/veterans", "", adminToken);
        assert(listR.status == 200);
        assert(parseJsonOrDie(listR.body)["count"].asInt() == 2);

        // Search using Binary Search by ID
        auto searchR = sendHttp(port, "GET", "/api/veterans/search?veteran_id=" + std::to_string(vet1Id), "", adminToken);
        assert(searchR.status == 200);
        auto sj = parseJsonOrDie(searchR.body);
        assert(sj["found"].asBool() == true);
        assert(sj["veteran"]["full_name"].asString() == "Ramesh Kulkarni");

        // Retrieve full profile
        auto profR = sendHttp(port, "GET", "/api/veterans/profile?id=VM-0001", "", adminToken);
        assert(profR.status == 200);
        assert(parseJsonOrDie(profR.body)["family_members"].asArray().size() == 2);

        // Update Veteran 2 safely via temporary-file replacement
        auto updR = sendHttp(port, "PUT", "/api/veterans/update",
                             "{\"id\":" + std::to_string(vet2Id) + ",\"city\":\"Nashik\",\"blood_group\":\"A+\"}",
                             adminToken);
        assert(updR.status == 200);
        auto uj = parseJsonOrDie(updR.body);
        assert(uj["veteran"]["city"].asString() == "Nashik");
        assert(uj["veteran"]["blood_group"].asString() == "A+");

        // Dashboard Stats & Charts (Real file records, emergency_history empty -> has_emergency_data == false)
        auto statsR = sendHttp(port, "GET", "/api/dashboard/stats", "", adminToken);
        assert(statsR.status == 200);
        auto stj = parseJsonOrDie(statsR.body);
        assert(stj["total_veterans"].asInt() == 2);
        assert(stj["total_family_members"].asInt() == 3);
        assert(stj["veterans_with_family"].asInt() == 2);
        assert(stj["veterans_with_coordinates"].asInt() == 1);
        assert(stj["emergency_history_count"].asInt() == 0);

        auto chartsR = sendHttp(port, "GET", "/api/dashboard/charts", "", adminToken);
        assert(chartsR.status == 200);
        auto cj = parseJsonOrDie(chartsR.body);
        assert(cj["has_emergency_data"].asBool() == false);
        assert(cj["blood_group_distribution"].asArray().size() == 2);

        // Locations endpoint for Google Maps
        auto locR = sendHttp(port, "GET", "/api/locations", "", adminToken);
        assert(locR.status == 200);
        auto lj = parseJsonOrDie(locR.body);
        assert(lj["total_veterans"].asInt() == 2);
        assert(lj["with_coordinates"].asInt() == 1);

        // Activity endpoint
        auto actR = sendHttp(port, "GET", "/api/dashboard/activity", "", adminToken);
        assert(actR.status == 200);
        assert(parseJsonOrDie(actR.body)["count"].asInt() >= 3);

        // Delete Veteran 1 -> verify veteran & its 2 linked family members removed cleanly
        auto delR = sendHttp(port, "DELETE", "/api/veterans/delete?id=" + std::to_string(vet1Id), "", adminToken);
        assert(delR.status == 200);
        auto dj = parseJsonOrDie(delR.body);
        assert(dj["deleted_family_members"].asInt() == 2);

        auto statsAfter = parseJsonOrDie(sendHttp(port, "GET", "/api/dashboard/stats", "", adminToken).body);
        assert(statsAfter["total_veterans"].asInt() == 1);
        assert(statsAfter["total_family_members"].asInt() == 1);

        // =====================================================================
        // Phase 2 Tests: Emergency URLs, Privacy Filtering, Revoke, Regenerate
        // =====================================================================
        std::cout << "[TEST 4] Phase 2 Emergency Links, Privacy, Revocation & Regeneration..." << std::endl;

        // Admin-only routes require auth
        assert(sendHttp(port, "GET", "/api/veterans/" + std::to_string(vet2Id) + "/emergency-link").status == 401);

        // Retrieve persisted link after server restart
        auto getLinkR = sendHttp(port, "GET", "/api/veterans/" + std::to_string(vet2Id) + "/emergency-link", "", adminToken);
        assert(getLinkR.status == 200);
        assert(parseJsonOrDie(getLinkR.body)["emergency_url"].asString().find(vet2Token) != std::string::npos);

        // Public HTML page route /emergency/{token}
        auto pubHtml = sendHttp(port, "GET", "/emergency/" + vet2Token);
        assert(pubHtml.status == 200 && pubHtml.body.find("VridhaMitra Approved Emergency Profile") != std::string::npos);

        // Public JSON route reflects updated Veteran 2 info & hides private fields
        auto pubJson = sendHttp(port, "GET", "/api/emergency/" + vet2Token);
        assert(pubJson.status == 200);
        auto pj = parseJsonOrDie(pubJson.body)["emergency_profile"];
        assert(pj["full_name"].asString() == "Savitri Deshmukh");
        assert(pj["city"].asString() == "Nashik");
        assert(pj["blood_group"].asString() == "A+");
        assert(pj["family_contacts"].asArray().size() == 1);
        assert(!pj.has("email"));
        assert(!pj.has("address"));
        assert(!pj.has("latitude"));

        // Invalid token -> 404
        auto invR = sendHttp(port, "GET", "/api/emergency/nonexistent-token-1234567890");
        assert(invR.status == 404);
        assert(parseJsonOrDie(invR.body)["code"].asString() == "TOKEN_INVALID");

        // Regenerate link -> old vet2Token stops working (410 TOKEN_REVOKED), new token works (200)
        auto regenR = sendHttp(port, "POST", "/api/veterans/" + std::to_string(vet2Id) + "/regenerate-emergency-link", "{}", adminToken);
        assert(regenR.status == 200);
        std::string url2New = parseJsonOrDie(regenR.body)["emergency_url"].asString();
        std::string vet2NewToken = url2New.substr(std::string("https://vridhamitra.test/emergency/").size());
        assert(vet2NewToken != vet2Token);

        auto oldTokCheck = sendHttp(port, "GET", "/api/emergency/" + vet2Token);
        assert(oldTokCheck.status == 410);
        assert(parseJsonOrDie(oldTokCheck.body)["code"].asString() == "TOKEN_REVOKED");
        assert(sendHttp(port, "GET", "/api/emergency/" + vet2NewToken).status == 200);

        // Consent disabled -> 403 CONSENT_DISABLED
        auto consentOff = sendHttp(port, "PUT", "/api/veterans/update",
                                   "{\"id\":" + std::to_string(vet2Id) + ",\"emergency_consent\":false}",
                                   adminToken);
        assert(consentOff.status == 200);
        auto consentCheck = sendHttp(port, "GET", "/api/emergency/" + vet2NewToken);
        assert(consentCheck.status == 403);
        assert(parseJsonOrDie(consentCheck.body)["code"].asString() == "CONSENT_DISABLED");

        // Revoke link -> 410 TOKEN_REVOKED
        auto revR = sendHttp(port, "POST", "/api/veterans/" + std::to_string(vet2Id) + "/revoke-emergency-link", "{}", adminToken);
        assert(revR.status == 200);
        auto revCheck = sendHttp(port, "GET", "/api/emergency/" + vet2NewToken);
        assert(revCheck.status == 410);

        // Rate limiter test (limit is 30 req/60s -> hit until 429)
        bool hit429 = false;
        for (int i = 0; i < 35; ++i) {
            auto rl = sendHttp(port, "GET", "/api/emergency/nonexistent-token-1234567890");
            if (rl.status == 429) {
                hit429 = true;
                break;
            }
        }
        assert(hit429);

        server.stop();
#ifdef _WIN32
        WaitForSingleObject(reinterpret_cast<HANDLE>(th), 3000);
        CloseHandle(reinterpret_cast<HANDLE>(th));
#else
        th.join();
#endif
    }

    // =========================================================================
    // Server Instance #3: LAN PC IP Configuration (empty PUBLIC_BASE_URL)
    // =========================================================================
    std::cout << "[TEST 5] PC IPv4 QR Generation, Validation & Token Reuse..." << std::endl;
    {
        FileManager fm(testDataDir);
        std::string initErr;
        assert(fm.initializeStorage(initErr));
        VeteranManager vm(fm);
        FamilyManager fam(fm);
        AuthenticationManager auth(fm, "phase1-test-secret-key", 3600);
        DashboardManager dash(fm, vm, fam);
        TokenManager tm("phase1-test-secret-key");
        EmergencyLinkManager elm(fm, tm, vm, fam, "", 8080);

        ServerContext ctx(fm, vm, fam, auth, dash, elm, "");
        HttpServer server;
        server.setStaticDir(staticDir);
        registerApiRoutes(server, ctx);

        std::string bindErr;
        assert(server.bindAndListen("127.0.0.1", 0, bindErr));
        int port = server.boundPort();

#ifdef _WIN32
        uintptr_t th = _beginthreadex(nullptr, 0, &serverThreadProc, &server, 0, nullptr);
        assert(th != 0);
#else
        std::thread th([&server]() { server.serveLoop(); });
#endif

        // Re-login on Server Instance #3
        auto loginR3 = sendHttp(port, "POST", "/api/login", "{\"username\":\"admin@vm.in\",\"password\":\"secret123\"}");
        assert(loginR3.status == 200);
        adminToken = parseJsonOrDie(loginR3.body)["access_token"].asString();

        // Register Veteran 3 without PC IP or PUBLIC_BASE_URL -> no silent localhost URL
        auto reg3 = sendHttp(port, "POST", "/api/veterans",
            "{\"full_name\":\"Mohan Kulkarni\",\"date_of_birth\":\"1949-08-15\",\"gender\":\"Male\","
            "\"mobile\":\"9811112222\",\"address\":\"78 MG Road\",\"city\":\"Pune\","
            "\"state\":\"Maharashtra\",\"postal_code\":\"411001\",\"blood_group\":\"B+\"}",
            adminToken);
        assert(reg3.status == 201);
        auto r3j = parseJsonOrDie(reg3.body);
        int vet3Id = r3j["veteran"]["id"].asInt();
        assert(r3j["emergency_link"]["needs_ip_configuration"].asBool() == true);
        assert(r3j["emergency_link"]["emergency_url"].asString().empty());

        std::string qrEndpoint = "/api/veterans/" + std::to_string(vet3Id) + "/generate-qr";

        // Auth required
        assert(sendHttp(port, "POST", qrEndpoint, "{\"pc_ip\":\"192.168.1.105\"}").status == 401);

        // Empty or invalid IPv4 addresses rejected with 400 (never silent localhost)
        assert(sendHttp(port, "POST", qrEndpoint, "{}", adminToken).status == 400);
        assert(sendHttp(port, "POST", qrEndpoint, "{\"pc_ip\":\"http://192.168.1.105\"}", adminToken).status == 400);
        assert(sendHttp(port, "POST", qrEndpoint, "{\"pc_ip\":\"127.0.0.1\"}", adminToken).status == 400);
        assert(sendHttp(port, "POST", qrEndpoint, "{\"pc_ip\":\"0.0.0.0\"}", adminToken).status == 400);
        assert(sendHttp(port, "POST", qrEndpoint, "{\"pc_ip\":\"192.168.1.999\"}", adminToken).status == 400);
        assert(sendHttp(port, "POST", qrEndpoint, "{\"pc_ip\":\"192.168.1.105:8080\"}", adminToken).status == 400);

        // Valid LAN IP generates http://<ip>:8080/emergency/<token>
        auto qr1 = sendHttp(port, "POST", qrEndpoint, "{\"pc_ip\":\"192.168.1.105\"}", adminToken);
        assert(qr1.status == 200);
        auto q1j = parseJsonOrDie(qr1.body);
        std::string url1 = q1j["emergency_url"].asString();
        const std::string pfx1 = "http://192.168.1.105:8080/emergency/";
        assert(url1.compare(0, pfx1.size(), pfx1) == 0);
        assert(q1j["pc_ip"].asString() == "192.168.1.105");
        assert(q1j["needs_ip_configuration"].asBool() == false);
        std::string tokA = url1.substr(pfx1.size());
        assert(tokA.size() >= 32);

        // Changing PC IP reuses existing token without unnecessary regeneration
        auto qr2 = sendHttp(port, "POST", qrEndpoint, "{\"pc_ip\":\"192.168.1.106\"}", adminToken);
        assert(qr2.status == 200);
        auto q2j = parseJsonOrDie(qr2.body);
        std::string url2 = q2j["emergency_url"].asString();
        const std::string pfx2 = "http://192.168.1.106:8080/emergency/";
        assert(url2.compare(0, pfx2.size(), pfx2) == 0);
        std::string tokB = url2.substr(pfx2.size());
        assert(tokB == tokA);

        // Verify persisted custom IP and suggested_pc_ip on GET emergency-link
        auto linkCheck = sendHttp(port, "GET", "/api/veterans/" + std::to_string(vet3Id) + "/emergency-link", "", adminToken);
        assert(linkCheck.status == 200);
        auto lcj = parseJsonOrDie(linkCheck.body);
        assert(lcj["emergency_url"].asString() == url2);
        assert(lcj["pc_ip"].asString() == "192.168.1.106");
        assert(lcj["suggested_pc_ip"].asString() == "192.168.1.106");

        // Verify token resolves emergency profile JSON & HTML
        assert(sendHttp(port, "GET", "/api/emergency/" + tokA).status == 200);
        assert(sendHttp(port, "GET", "/emergency/" + tokA).status == 200);

        server.stop();
#ifdef _WIN32
        WaitForSingleObject(reinterpret_cast<HANDLE>(th), 3000);
        CloseHandle(reinterpret_cast<HANDLE>(th));
#else
        th.join();
#endif
    }

    removeTestDirFiles(testDataDir);
#ifdef _WIN32
    RemoveDirectoryA(testDataDir.c_str());
#else
    rmdir(testDataDir.c_str());
#endif

    std::cout << "\nALL PHASE 1 & PHASE 2 TESTS PASSED SUCCESSFULLY!" << std::endl;
    return 0;
}
