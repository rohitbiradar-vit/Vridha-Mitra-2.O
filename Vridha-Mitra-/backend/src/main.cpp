#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_map>

#include "api_routes.hpp"
#include "auth_manager.hpp"
#include "crypto.hpp"
#include "dashboard_manager.hpp"
#include "emergency_link_manager.hpp"
#include "family_manager.hpp"
#include "file_manager.hpp"
#include "http_server.hpp"
#include "token_manager.hpp"
#include "veteran_manager.hpp"

namespace {

vridhamitra::HttpServer* g_server = nullptr;

void handleSignal(int) {
    std::cout << "\nShutting down VridhaMitra C++ OOP Backend Server..." << std::endl;
    if (g_server) {
        g_server->stop();
    }
}

std::string trimWhitespace(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        --end;
    }
    return s.substr(start, end - start);
}

void loadDotEnvFile(const std::string& path, std::unordered_map<std::string, std::string>& envMap) {
    std::ifstream file(path.c_str());
    if (!file.is_open()) return;

    std::string line;
    while (std::getline(file, line)) {
        line = trimWhitespace(line);
        if (line.empty() || line[0] == '#') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trimWhitespace(line.substr(0, eq));
        std::string val = trimWhitespace(line.substr(eq + 1));
        if (val.size() >= 2 &&
            ((val.front() == '"' && val.back() == '"') ||
             (val.front() == '\'' && val.back() == '\''))) {
            val = val.substr(1, val.size() - 2);
        }
        if (!key.empty()) {
            envMap[key] = val;
        }
    }
}

std::string getConfigValue(const std::unordered_map<std::string, std::string>& dotEnv,
                           const char* key,
                           const std::string& defaultVal) {
    const char* envVal = std::getenv(key);
    if (envVal != nullptr && envVal[0] != '\0') {
        return std::string(envVal);
    }
    auto it = dotEnv.find(key);
    if (it != dotEnv.end() && !it->second.empty()) {
        return it->second;
    }
    return defaultVal;
}

bool fileExists(const std::string& path) {
    std::ifstream f(path.c_str());
    return f.good();
}

std::string detectStaticDir(const std::unordered_map<std::string, std::string>& dotEnv) {
    std::string configured = getConfigValue(dotEnv, "STATIC_DIR", "");
    if (!configured.empty()) return configured;
    if (fileExists("index.html")) return ".";
    if (fileExists("../index.html")) return "..";
    if (fileExists("../../index.html")) return "../..";
    return ".";
}

} // namespace

int main() {
    std::unordered_map<std::string, std::string> dotEnv;
    loadDotEnvFile("../.env", dotEnv);
    loadDotEnvFile(".env", dotEnv);

    std::string bindHost = getConfigValue(dotEnv, "HOST", "0.0.0.0");
    int bindPort = std::atoi(getConfigValue(dotEnv, "PORT", "8080").c_str());
    if (bindPort <= 0 || bindPort > 65535) bindPort = 8080;

    std::string staticDir = detectStaticDir(dotEnv);
    std::string dataDir = getConfigValue(dotEnv, "DATA_DIR", staticDir + "/data");
    std::string publicBaseUrl = getConfigValue(dotEnv, "PUBLIC_BASE_URL", "");
    std::string googleMapsApiKey = getConfigValue(dotEnv, "GOOGLE_MAPS_API_KEY", "");

    vridhamitra::FileManager fileManager(dataDir);
    std::string initErr;
    if (!fileManager.initializeStorage(initErr)) {
        std::cerr << "[ERROR] Failed to initialize file storage: " << initErr << std::endl;
        return 1;
    }

    std::string sessionSecret = getConfigValue(dotEnv, "SESSION_SECRET", "");
    if (sessionSecret.empty()) {
        std::string secretPath = fileManager.getFilePath(".session_secret");
        std::ifstream sIn(secretPath.c_str(), std::ios::in);
        if (sIn.is_open()) {
            std::getline(sIn, sessionSecret);
            sessionSecret = trimWhitespace(sessionSecret);
        }
        if (sessionSecret.empty()) {
            sessionSecret = vridhamitra::crypto::generateSecureToken(32);
            std::ofstream sOut(secretPath.c_str(), std::ios::out | std::ios::trunc);
            if (sOut.is_open()) {
                sOut << sessionSecret << "\n";
                sOut.flush();
            }
        }
    }

    std::cout << "=========================================================" << std::endl;
    std::cout << "   VridhaMitra Backend Server                            " << std::endl;
    std::cout << "=========================================================" << std::endl;
    std::cout << "Listening: http://" << bindHost << ":" << bindPort << std::endl;
    std::cout << "Base URL : " << (publicBaseUrl.empty() ? "PC LAN IP via Dashboard (or set PUBLIC_BASE_URL)" : publicBaseUrl) << std::endl;
    std::cout << "Maps Key : " << (googleMapsApiKey.empty() ? "Not configured (see GOOGLE_MAPS_SETUP.md)" : "Configured") << std::endl;

    vridhamitra::VeteranManager veteranManager(fileManager);
    vridhamitra::FamilyManager familyManager(fileManager);
    vridhamitra::AuthenticationManager authManager(fileManager, sessionSecret, 86400);
    vridhamitra::DashboardManager dashboardManager(fileManager, veteranManager, familyManager);
    vridhamitra::TokenManager tokenManager(sessionSecret);
    vridhamitra::EmergencyLinkManager emergencyLinkManager(
        fileManager, tokenManager, veteranManager, familyManager, publicBaseUrl, bindPort
    );

    vridhamitra::ServerContext ctx(
        fileManager,
        veteranManager,
        familyManager,
        authManager,
        dashboardManager,
        emergencyLinkManager,
        googleMapsApiKey
    );

    vridhamitra::HttpServer server;
    server.setStaticDir(staticDir);
    vridhamitra::registerApiRoutes(server, ctx);

    g_server = &server;
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    std::cout << "[READY] Listening on http://" << bindHost << ":" << bindPort << std::endl;
    std::cout << "        Open http://localhost:" << bindPort << "/index.html in your browser." << std::endl;
    std::cout << "        Press Ctrl+C to stop." << std::endl;

    std::string listenErr;
    if (!server.listen(bindHost, bindPort, listenErr)) {
        std::cerr << "[ERROR] " << listenErr << std::endl;
        return 1;
    }

    return 0;
}
