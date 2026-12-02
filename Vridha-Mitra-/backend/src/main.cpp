#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_map>

#include "api_routes.hpp"
#include "database.hpp"
#include "http_server.hpp"

namespace {

vridhamitra::HttpServer* g_server = nullptr;

void handleSignal(int) {
    if (g_server) {
        std::cout << "\nShutting down VridhaMitra C++ Backend Server..." << std::endl;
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

    vridhamitra::DbConfig dbConfig;
    dbConfig.host = getConfigValue(dotEnv, "DB_HOST", "localhost");
    dbConfig.port = static_cast<unsigned int>(std::strtoul(getConfigValue(dotEnv, "DB_PORT", "3306").c_str(), nullptr, 10));
    dbConfig.user = getConfigValue(dotEnv, "DB_USER", "root");
    dbConfig.password = getConfigValue(dotEnv, "DB_PASSWORD", "root123");
    dbConfig.database = getConfigValue(dotEnv, "DB_NAME", "vridhamitra");
    dbConfig.mysql_cli_path = getConfigValue(dotEnv, "MYSQL_CLI", "");

    std::string bindHost = getConfigValue(dotEnv, "HOST", "0.0.0.0");
    int bindPort = std::atoi(getConfigValue(dotEnv, "PORT", "8080").c_str());
    if (bindPort <= 0 || bindPort > 65535) bindPort = 8080;

    std::string staticDir = detectStaticDir(dotEnv);

    std::cout << "=====================================================" << std::endl;
    std::cout << "   VridhaMitra High-Performance C++14 Backend Server " << std::endl;
    std::cout << "=====================================================" << std::endl;
#if defined(VRIDHAMITRA_MYSQL_CLI)
    std::cout << "DB Driver: MySQL 8.0 CLI Bridge (32-bit MinGW mode)" << std::endl;
#else
    std::cout << "DB Driver: MySQL Native C API (libmysql prepared stmts)" << std::endl;
#endif
    std::cout << "Database : mysql://" << dbConfig.user << "@" << dbConfig.host
              << ":" << dbConfig.port << "/" << dbConfig.database << std::endl;
    std::cout << "Frontend : Serving static files from '" << staticDir << "'" << std::endl;

    vridhamitra::ActiveMySQLDatabase db(dbConfig);
    std::string dbErr;
    if (db.testConnection(dbErr)) {
        std::cout << "[OK] Connected to MySQL database '" << dbConfig.database << "'." << std::endl;
    } else {
        std::cerr << "[WARN] Initial MySQL connection check failed: " << dbErr << std::endl;
        std::cerr << "       Ensure MySQL is running and DB_HOST/DB_USER/DB_PASSWORD/DB_NAME are set in .env." << std::endl;
    }

    vridhamitra::HttpServer server;
    server.setStaticDir(staticDir);
    vridhamitra::registerApiRoutes(server, db);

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
