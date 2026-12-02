#ifndef VRIDHAMITRA_DATABASE_HPP
#define VRIDHAMITRA_DATABASE_HPP

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#if defined(VRIDHAMITRA_MYSQL_CLI)
  #ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
      #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
      #define NOMINMAX
    #endif
    #include <winsock2.h>
    #include <windows.h>
  #endif
#elif !defined(VRIDHAMITRA_NO_MYSQL)
  #ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
      #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
      #define NOMINMAX
    #endif
    #include <winsock2.h>
  #endif
  #include <mysql.h>
#endif

namespace vridhamitra {

struct DbConfig {
    std::string host = "localhost";
    unsigned int port = 3306;
    std::string user = "root";
    std::string password = "root123";
    std::string database = "vridhamitra";
    std::string mysql_cli_path; // Optional override for 32-bit MinGW CLI bridge mode
};

struct RegisterInput {
    std::string first_name;
    std::string last_name;
    std::string username; // stored in users.email
    std::string password;
    std::string mobile;
    std::string role;

    bool has_age = false;
    int age = 0;

    bool has_gender = false;
    std::string gender;

    bool has_blood_group = false;
    std::string blood_group;

    bool has_emergency_contact = false;
    std::string emergency_contact;

    bool has_aadhaar = false;
    std::string aadhaar;
};

struct UserProfile {
    std::string first_name;
    std::string last_name;
    std::string email;
    std::string role;
    std::string mobile;
};

struct DashboardAlert {
    bool found = false;
    std::string latest_scan_time;
    std::string first_name;
    std::string last_name;
    std::string blood_group;
    double lat = 20.0059;
    double lng = 73.7602;
};

class IDatabase {
public:
    virtual ~IDatabase() = default;

    virtual bool testConnection(std::string& error) = 0;
    virtual bool registerUser(const RegisterInput& input, std::string& error) = 0;
    virtual bool loginUser(const std::string& email,
                           const std::string& password,
                           bool& authenticated,
                           UserProfile& profile,
                           std::string& error) = 0;
    virtual bool triggerSos(const std::string& email,
                            double lat,
                            double lng,
                            bool& veteranFound,
                            std::string& error) = 0;
    virtual bool getDashboardStatus(const std::string& email,
                                    DashboardAlert& alert,
                                    std::string& error) = 0;
    virtual bool resolveSos(const std::string& email, std::string& error) = 0;
};

#if defined(VRIDHAMITRA_MYSQL_CLI) && defined(_WIN32)

// =============================================================================
// MySQL 8.0 Native CLI Bridge for 32-bit MinGW (GCC 6.3.0, C++14)
// Connects a 32-bit C++ server to a 64-bit MySQL Server installation via
// Win32 CreateProcessA pipes (no cmd.exe shell) with strict SQL escaping.
// =============================================================================
class MySQLCliDatabase : public IDatabase {
public:
    explicit MySQLCliDatabase(const DbConfig& config) : config_(config) {
        mysql_exe_ = resolveMysqlExe(config.mysql_cli_path);
    }

    const std::string& mysqlExePath() const { return mysql_exe_; }

    bool testConnection(std::string& error) override {
        std::string out;
        return runSql("SELECT 1;", out, error);
    }

    bool registerUser(const RegisterInput& input, std::string& error) override {
        std::string roleLower = input.role;
        std::transform(roleLower.begin(), roleLower.end(), roleLower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        std::ostringstream sql;
        sql << "START TRANSACTION;\n";
        sql << "INSERT INTO users (first_name, last_name, email, mobile, password, role) VALUES ("
            << sqlString(input.first_name) << ", "
            << sqlString(input.last_name) << ", "
            << sqlString(input.username) << ", "
            << sqlString(input.mobile) << ", "
            << sqlString(input.password) << ", "
            << sqlString(roleLower) << ");\n";

        if (roleLower == "veteran") {
            sql << "INSERT INTO veteran_details "
                << "(user_id, age, gender, blood_group, emergency_contact, aadhaar_number) VALUES ("
                << "LAST_INSERT_ID(), "
                << (input.has_age ? std::to_string(input.age) : std::string("NULL")) << ", "
                << sqlOptionalString(input.has_gender, input.gender) << ", "
                << sqlOptionalString(input.has_blood_group, input.blood_group) << ", "
                << sqlOptionalString(input.has_emergency_contact, input.emergency_contact) << ", "
                << sqlOptionalString(input.has_aadhaar, input.aadhaar) << ");\n";
        }
        sql << "COMMIT;\n";

        std::string out;
        return runSql(sql.str(), out, error);
    }

    bool loginUser(const std::string& email,
                   const std::string& password,
                   bool& authenticated,
                   UserProfile& profile,
                   std::string& error) override {
        authenticated = false;
        std::ostringstream sql;
        sql << "SELECT COALESCE(first_name, ''), COALESCE(last_name, ''), "
            << "COALESCE(email, ''), COALESCE(role, ''), COALESCE(mobile, '') "
            << "FROM users WHERE email = " << sqlString(email)
            << " AND password = " << sqlString(password)
            << " LIMIT 1;";

        std::string out;
        if (!runSql(sql.str(), out, error)) return false;

        std::string line = firstNonEmptyLine(out);
        if (line.empty()) {
            authenticated = false;
            return true;
        }

        std::vector<std::string> cols = splitBatchRow(line);
        if (cols.size() < 5) {
            error = "Unexpected result columns from MySQL login query";
            return false;
        }

        profile.first_name = cols[0];
        profile.last_name  = cols[1];
        profile.email      = cols[2];
        profile.role       = cols[3];
        profile.mobile     = cols[4];
        authenticated = true;
        return true;
    }

    bool triggerSos(const std::string& email,
                    double lat,
                    double lng,
                    bool& veteranFound,
                    std::string& error) override {
        veteranFound = false;
        if (!std::isfinite(lat) || !std::isfinite(lng)) {
            error = "Invalid GPS coordinates";
            return false;
        }

        std::ostringstream findSql;
        findSql << "SELECT user_id FROM users WHERE email = " << sqlString(email) << " LIMIT 1;";
        std::string findOut;
        if (!runSql(findSql.str(), findOut, error)) return false;

        std::string idLine = firstNonEmptyLine(findOut);
        if (idLine.empty()) {
            veteranFound = false;
            return true;
        }

        char* endptr = nullptr;
        long long veteranId = std::strtoll(idLine.c_str(), &endptr, 10);
        if (endptr == idLine.c_str()) {
            error = "Failed to parse veteran user_id from MySQL";
            return false;
        }
        veteranFound = true;

        std::ostringstream txSql;
        txSql << "START TRANSACTION;\n"
              << "UPDATE sos_logs SET status = 'resolved' "
              << "WHERE veteran_id = " << veteranId << " AND status = 'active';\n"
              << "INSERT INTO sos_logs (veteran_id, latitude, longitude, status) VALUES ("
              << veteranId << ", "
              << std::fixed << std::setprecision(7) << lat << ", "
              << std::fixed << std::setprecision(7) << lng << ", 'active');\n"
              << "COMMIT;\n";

        std::string txOut;
        return runSql(txSql.str(), txOut, error);
    }

    bool getDashboardStatus(const std::string& email,
                            DashboardAlert& alert,
                            std::string& error) override {
        alert = DashboardAlert{};
        std::ostringstream sql;
        sql << "SELECT COALESCE(a.first_name, ''), COALESCE(a.last_name, ''), "
            << "COALESCE(a.blood_group, 'Unknown'), "
            << "CAST(a.latitude AS DOUBLE), CAST(a.longitude AS DOUBLE), "
            << "DATE_FORMAT(a.scanned_at, '%Y-%m-%d %H:%i:%s') "
            << "FROM active_emergency_dispatch a "
            << "JOIN users u ON a.veteran_id = u.user_id "
            << "WHERE u.email = " << sqlString(email)
            << " ORDER BY a.scanned_at DESC LIMIT 1;";

        std::string out;
        if (!runSql(sql.str(), out, error)) return false;

        std::string line = firstNonEmptyLine(out);
        if (line.empty()) {
            alert.found = false;
            return true;
        }

        std::vector<std::string> cols = splitBatchRow(line);
        if (cols.size() < 6) {
            error = "Unexpected result columns from active_emergency_dispatch query";
            return false;
        }

        alert.found = true;
        alert.first_name = cols[0];
        alert.last_name = cols[1];
        alert.blood_group = cols[2].empty() ? "Unknown" : cols[2];
        alert.lat = std::strtod(cols[3].c_str(), nullptr);
        alert.lng = std::strtod(cols[4].c_str(), nullptr);
        alert.latest_scan_time = cols[5];
        return true;
    }

    bool resolveSos(const std::string& email, std::string& error) override {
        std::ostringstream sql;
        sql << "START TRANSACTION;\n"
            << "UPDATE sos_logs s "
            << "JOIN users u ON s.veteran_id = u.user_id "
            << "SET s.status = 'resolved' "
            << "WHERE u.email = " << sqlString(email) << " AND s.status = 'active';\n"
            << "COMMIT;\n";

        std::string out;
        return runSql(sql.str(), out, error);
    }

private:
    DbConfig config_;
    std::string mysql_exe_;

    static bool fileExists(const std::string& path) {
        std::ifstream f(path.c_str());
        return f.good();
    }

    static std::string resolveMysqlExe(const std::string& configured) {
        if (!configured.empty() && fileExists(configured)) return configured;
        const char* candidates[] = {
            "C:\\Program Files\\MySQL\\MySQL Server 8.0\\bin\\mysql.exe",
            "C:\\Program Files\\MySQL\\MySQL Server 8.4\\bin\\mysql.exe",
            "C:\\Program Files\\MySQL\\MySQL Server 9.0\\bin\\mysql.exe",
            "C:\\xampp\\mysql\\bin\\mysql.exe"
        };
        for (const char* p : candidates) {
            if (fileExists(p)) return std::string(p);
        }
        return "mysql.exe";
    }

    static std::string sqlString(const std::string& s) {
        std::string out;
        out.reserve(s.size() + 8);
        out.push_back('\'');
        for (char c : s) {
            switch (c) {
                case '\\': out += "\\\\"; break;
                case '\'': out += "\\'";  break;
                case '\0': out += "\\0";  break;
                case '\n': out += "\\n";  break;
                case '\r': out += "\\r";  break;
                case '\x1a': out += "\\Z"; break;
                default: out.push_back(c); break;
            }
        }
        out.push_back('\'');
        return out;
    }

    static std::string sqlOptionalString(bool present, const std::string& s) {
        return present ? sqlString(s) : std::string("NULL");
    }

    static std::string trim(const std::string& s) {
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

    static std::string firstNonEmptyLine(const std::string& text) {
        std::istringstream iss(text);
        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) return line;
        }
        return "";
    }

    static std::string unescapeBatchField(const std::string& field) {
        if (field == "NULL") return "";
        std::string out;
        out.reserve(field.size());
        for (size_t i = 0; i < field.size(); ++i) {
            if (field[i] == '\\' && i + 1 < field.size()) {
                char next = field[++i];
                switch (next) {
                    case 't':  out.push_back('\t'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case '0':  out.push_back('\0'); break;
                    case '\\': out.push_back('\\'); break;
                    default:   out.push_back(next); break;
                }
            } else {
                out.push_back(field[i]);
            }
        }
        return out;
    }

    static std::vector<std::string> splitBatchRow(const std::string& line) {
        std::vector<std::string> cols;
        size_t start = 0;
        while (true) {
            size_t tab = line.find('\t', start);
            if (tab == std::string::npos) {
                cols.push_back(unescapeBatchField(line.substr(start)));
                break;
            }
            cols.push_back(unescapeBatchField(line.substr(start, tab - start)));
            start = tab + 1;
        }
        return cols;
    }

    std::vector<char> buildEnvBlock() const {
        std::vector<char> block;
        LPCH envStrings = GetEnvironmentStringsA();
        if (envStrings) {
            const char* p = envStrings;
            while (*p) {
                size_t len = std::strlen(p);
                // Skip any existing MYSQL_PWD entry so ours takes effect
                bool isMysqlPwd = (len >= 10 &&
                                   (p[0] == 'M' || p[0] == 'm') &&
                                   (p[1] == 'Y' || p[1] == 'y') &&
                                   (p[2] == 'S' || p[2] == 's') &&
                                   (p[3] == 'Q' || p[3] == 'q') &&
                                   (p[4] == 'L' || p[4] == 'l') &&
                                   p[5] == '_' &&
                                   (p[6] == 'P' || p[6] == 'p') &&
                                   (p[7] == 'W' || p[7] == 'w') &&
                                   (p[8] == 'D' || p[8] == 'd') &&
                                   p[9] == '=');
                if (!isMysqlPwd) {
                    block.insert(block.end(), p, p + len + 1);
                }
                p += len + 1;
            }
            FreeEnvironmentStringsA(envStrings);
        }
        std::string pwdEntry = "MYSQL_PWD=" + config_.password;
        block.insert(block.end(), pwdEntry.begin(), pwdEntry.end());
        block.push_back('\0');
        block.push_back('\0');
        return block;
    }

    static std::string readAllPipe(HANDLE pipe) {
        std::string data;
        char buf[4096];
        DWORD bytesRead = 0;
        while (ReadFile(pipe, buf, sizeof(buf), &bytesRead, nullptr) && bytesRead > 0) {
            data.append(buf, bytesRead);
        }
        return data;
    }

    bool runSql(const std::string& sql, std::string& stdoutOut, std::string& error) const {
        SECURITY_ATTRIBUTES sa;
        sa.nLength = sizeof(SECURITY_ATTRIBUTES);
        sa.bInheritHandle = TRUE;
        sa.lpSecurityDescriptor = nullptr;

        HANDLE stdinRead = nullptr, stdinWrite = nullptr;
        HANDLE stdoutRead = nullptr, stdoutWrite = nullptr;
        HANDLE stderrRead = nullptr, stderrWrite = nullptr;

        if (!CreatePipe(&stdinRead, &stdinWrite, &sa, 0) ||
            !CreatePipe(&stdoutRead, &stdoutWrite, &sa, 0) ||
            !CreatePipe(&stderrRead, &stderrWrite, &sa, 0)) {
            if (stdinRead) CloseHandle(stdinRead);
            if (stdinWrite) CloseHandle(stdinWrite);
            if (stdoutRead) CloseHandle(stdoutRead);
            if (stdoutWrite) CloseHandle(stdoutWrite);
            if (stderrRead) CloseHandle(stderrRead);
            if (stderrWrite) CloseHandle(stderrWrite);
            error = "Failed to create Win32 pipes for MySQL CLI";
            return false;
        }

        SetHandleInformation(stdinWrite, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(stdoutRead, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(stderrRead, HANDLE_FLAG_INHERIT, 0);

        std::ostringstream cmd;
        cmd << "\"" << mysql_exe_ << "\""
            << " --host=" << config_.host
            << " --port=" << config_.port
            << " --user=" << config_.user
            << " --database=" << config_.database
            << " --batch --skip-column-names --default-character-set=utf8mb4";
        std::string cmdStr = cmd.str();
        std::vector<char> cmdBuf(cmdStr.begin(), cmdStr.end());
        cmdBuf.push_back('\0');

        std::vector<char> envBlock = buildEnvBlock();

        STARTUPINFOA si;
        std::memset(&si, 0, sizeof(si));
        si.cb = sizeof(STARTUPINFOA);
        si.hStdInput = stdinRead;
        si.hStdOutput = stdoutWrite;
        si.hStdError = stderrWrite;
        si.dwFlags = STARTF_USESTDHANDLES;

        PROCESS_INFORMATION pi;
        std::memset(&pi, 0, sizeof(pi));

        BOOL created = CreateProcessA(
            nullptr,
            cmdBuf.data(),
            nullptr,
            nullptr,
            TRUE,
            CREATE_NO_WINDOW,
            envBlock.data(),
            nullptr,
            &si,
            &pi
        );

        CloseHandle(stdinRead);
        CloseHandle(stdoutWrite);
        CloseHandle(stderrWrite);

        if (!created) {
            CloseHandle(stdinWrite);
            CloseHandle(stdoutRead);
            CloseHandle(stderrRead);
            error = "Failed to launch mysql.exe at '" + mysql_exe_ + "'. Set MYSQL_CLI in .env if installed elsewhere.";
            return false;
        }

        // Write SQL to child stdin and close write end to signal EOF
        size_t totalWritten = 0;
        while (totalWritten < sql.size()) {
            DWORD written = 0;
            if (!WriteFile(stdinWrite,
                           sql.data() + totalWritten,
                           static_cast<DWORD>(sql.size() - totalWritten),
                           &written,
                           nullptr) || written == 0) {
                break;
            }
            totalWritten += written;
        }
        CloseHandle(stdinWrite);

        stdoutOut = readAllPipe(stdoutRead);
        std::string stderrOut = readAllPipe(stderrRead);
        CloseHandle(stdoutRead);
        CloseHandle(stderrRead);

        DWORD waitRes = WaitForSingleObject(pi.hProcess, 15000);
        DWORD exitCode = 1;
        if (waitRes == WAIT_OBJECT_0) {
            GetExitCodeProcess(pi.hProcess, &exitCode);
        } else {
            TerminateProcess(pi.hProcess, 1);
            error = "MySQL query timed out";
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            return false;
        }

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);

        if (exitCode != 0) {
            std::string trimmedErr = trim(stderrOut);
            error = trimmedErr.empty() ? "MySQL command failed" : trimmedErr;
            return false;
        }
        return true;
    }
};

using ActiveMySQLDatabase = MySQLCliDatabase;

#elif !defined(VRIDHAMITRA_NO_MYSQL)

class MySQLDatabase : public IDatabase {
public:
    using MysqlBool = typename std::remove_pointer<decltype(MYSQL_BIND::is_null)>::type;

    explicit MySQLDatabase(const DbConfig& config) : config_(config) {
        mysql_library_init(0, nullptr, nullptr);
    }

    ~MySQLDatabase() override {
        mysql_library_end();
    }

    MySQLDatabase(const MySQLDatabase&) = delete;
    MySQLDatabase& operator=(const MySQLDatabase&) = delete;

    bool testConnection(std::string& error) override {
        ThreadGuard tg;
        ConnGuard conn(openConnection(error));
        return conn.get() != nullptr;
    }

    bool registerUser(const RegisterInput& input, std::string& error) override {
        ThreadGuard tg;
        ConnGuard conn(openConnection(error));
        if (!conn.get()) return false;

        if (mysql_query(conn.get(), "START TRANSACTION") != 0) {
            error = mysql_error(conn.get());
            return false;
        }

        std::string roleLower = input.role;
        std::transform(roleLower.begin(), roleLower.end(), roleLower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        // 1. Insert into users
        const char* insertUserSql =
            "INSERT INTO users (first_name, last_name, email, mobile, password, role) "
            "VALUES (?, ?, ?, ?, ?, ?)";
        StmtGuard userStmt(mysql_stmt_init(conn.get()));
        if (!userStmt.get() ||
            mysql_stmt_prepare(userStmt.get(), insertUserSql, static_cast<unsigned long>(std::strlen(insertUserSql))) != 0) {
            error = userStmt.get() ? mysql_stmt_error(userStmt.get()) : mysql_error(conn.get());
            mysql_rollback(conn.get());
            return false;
        }

        MYSQL_BIND userParams[6];
        std::memset(userParams, 0, sizeof(userParams));
        unsigned long userLens[6];
        bindStringParam(userParams[0], input.first_name, userLens[0]);
        bindStringParam(userParams[1], input.last_name, userLens[1]);
        bindStringParam(userParams[2], input.username, userLens[2]);
        bindStringParam(userParams[3], input.mobile, userLens[3]);
        bindStringParam(userParams[4], input.password, userLens[4]);
        bindStringParam(userParams[5], roleLower, userLens[5]);

        if (mysql_stmt_bind_param(userStmt.get(), userParams) != 0 ||
            mysql_stmt_execute(userStmt.get()) != 0) {
            error = mysql_stmt_error(userStmt.get());
            mysql_rollback(conn.get());
            return false;
        }

        long long newUserId = static_cast<long long>(mysql_stmt_insert_id(userStmt.get()));

        // 2. Insert veteran details if role == "veteran"
        if (roleLower == "veteran") {
            const char* insertVetSql =
                "INSERT INTO veteran_details "
                "(user_id, age, gender, blood_group, emergency_contact, aadhaar_number) "
                "VALUES (?, ?, ?, ?, ?, ?)";
            StmtGuard vetStmt(mysql_stmt_init(conn.get()));
            if (!vetStmt.get() ||
                mysql_stmt_prepare(vetStmt.get(), insertVetSql, static_cast<unsigned long>(std::strlen(insertVetSql))) != 0) {
                error = vetStmt.get() ? mysql_stmt_error(vetStmt.get()) : mysql_error(conn.get());
                mysql_rollback(conn.get());
                return false;
            }

            MYSQL_BIND vetParams[6];
            std::memset(vetParams, 0, sizeof(vetParams));
            unsigned long vetLens[6] = {0, 0, 0, 0, 0, 0};
            int ageVal = input.age;

            vetParams[0].buffer_type = MYSQL_TYPE_LONGLONG;
            vetParams[0].buffer = &newUserId;

            if (input.has_age) {
                vetParams[1].buffer_type = MYSQL_TYPE_LONG;
                vetParams[1].buffer = &ageVal;
            } else {
                vetParams[1].buffer_type = MYSQL_TYPE_NULL;
            }

            bindOptionalStringParam(vetParams[2], input.has_gender, input.gender, vetLens[2]);
            bindOptionalStringParam(vetParams[3], input.has_blood_group, input.blood_group, vetLens[3]);
            bindOptionalStringParam(vetParams[4], input.has_emergency_contact, input.emergency_contact, vetLens[4]);
            bindOptionalStringParam(vetParams[5], input.has_aadhaar, input.aadhaar, vetLens[5]);

            if (mysql_stmt_bind_param(vetStmt.get(), vetParams) != 0 ||
                mysql_stmt_execute(vetStmt.get()) != 0) {
                error = mysql_stmt_error(vetStmt.get());
                mysql_rollback(conn.get());
                return false;
            }
        }

        if (mysql_commit(conn.get()) != 0) {
            error = mysql_error(conn.get());
            mysql_rollback(conn.get());
            return false;
        }
        return true;
    }

    bool loginUser(const std::string& email,
                   const std::string& password,
                   bool& authenticated,
                   UserProfile& profile,
                   std::string& error) override {
        authenticated = false;
        ThreadGuard tg;
        ConnGuard conn(openConnection(error));
        if (!conn.get()) return false;

        const char* sql =
            "SELECT first_name, last_name, email, role, mobile "
            "FROM users WHERE email = ? AND password = ? LIMIT 1";
        StmtGuard stmt(mysql_stmt_init(conn.get()));
        if (!stmt.get() ||
            mysql_stmt_prepare(stmt.get(), sql, static_cast<unsigned long>(std::strlen(sql))) != 0) {
            error = stmt.get() ? mysql_stmt_error(stmt.get()) : mysql_error(conn.get());
            return false;
        }

        MYSQL_BIND params[2];
        std::memset(params, 0, sizeof(params));
        unsigned long paramLens[2];
        bindStringParam(params[0], email, paramLens[0]);
        bindStringParam(params[1], password, paramLens[1]);

        if (mysql_stmt_bind_param(stmt.get(), params) != 0 ||
            mysql_stmt_execute(stmt.get()) != 0) {
            error = mysql_stmt_error(stmt.get());
            return false;
        }

        char firstBuf[256] = {0};
        char lastBuf[256] = {0};
        char emailBuf[256] = {0};
        char roleBuf[64] = {0};
        char mobileBuf[64] = {0};
        unsigned long outLens[5] = {0};
        MysqlBool isNulls[5] = {0};

        MYSQL_BIND results[5];
        std::memset(results, 0, sizeof(results));
        bindStringResult(results[0], firstBuf, sizeof(firstBuf), outLens[0], isNulls[0]);
        bindStringResult(results[1], lastBuf, sizeof(lastBuf), outLens[1], isNulls[1]);
        bindStringResult(results[2], emailBuf, sizeof(emailBuf), outLens[2], isNulls[2]);
        bindStringResult(results[3], roleBuf, sizeof(roleBuf), outLens[3], isNulls[3]);
        bindStringResult(results[4], mobileBuf, sizeof(mobileBuf), outLens[4], isNulls[4]);

        if (mysql_stmt_bind_result(stmt.get(), results) != 0 ||
            mysql_stmt_store_result(stmt.get()) != 0) {
            error = mysql_stmt_error(stmt.get());
            return false;
        }

        int fetchStatus = mysql_stmt_fetch(stmt.get());
        if (fetchStatus == 0 || fetchStatus == MYSQL_DATA_TRUNCATED) {
            profile.first_name = extractString(firstBuf, sizeof(firstBuf), outLens[0], isNulls[0]);
            profile.last_name  = extractString(lastBuf, sizeof(lastBuf), outLens[1], isNulls[1]);
            profile.email      = extractString(emailBuf, sizeof(emailBuf), outLens[2], isNulls[2]);
            profile.role       = extractString(roleBuf, sizeof(roleBuf), outLens[3], isNulls[3]);
            profile.mobile     = extractString(mobileBuf, sizeof(mobileBuf), outLens[4], isNulls[4]);
            authenticated = true;
            return true;
        }
        if (fetchStatus == MYSQL_NO_DATA) {
            authenticated = false;
            return true;
        }

        error = mysql_stmt_error(stmt.get());
        return false;
    }

    bool triggerSos(const std::string& email,
                    double lat,
                    double lng,
                    bool& veteranFound,
                    std::string& error) override {
        veteranFound = false;
        ThreadGuard tg;
        ConnGuard conn(openConnection(error));
        if (!conn.get()) return false;

        if (mysql_query(conn.get(), "START TRANSACTION") != 0) {
            error = mysql_error(conn.get());
            return false;
        }

        long long veteranId = 0;
        bool found = false;
        if (!findUserIdByEmail(conn.get(), email, found, veteranId, error)) {
            mysql_rollback(conn.get());
            return false;
        }
        if (!found) {
            mysql_rollback(conn.get());
            veteranFound = false;
            return true;
        }
        veteranFound = true;

        // Resolve any previously active SOS for this veteran
        const char* resolveSql =
            "UPDATE sos_logs SET status = 'resolved' WHERE veteran_id = ? AND status = 'active'";
        {
            StmtGuard updateStmt(mysql_stmt_init(conn.get()));
            if (!updateStmt.get() ||
                mysql_stmt_prepare(updateStmt.get(), resolveSql, static_cast<unsigned long>(std::strlen(resolveSql))) != 0) {
                error = updateStmt.get() ? mysql_stmt_error(updateStmt.get()) : mysql_error(conn.get());
                mysql_rollback(conn.get());
                return false;
            }
            MYSQL_BIND p[1];
            std::memset(p, 0, sizeof(p));
            p[0].buffer_type = MYSQL_TYPE_LONGLONG;
            p[0].buffer = &veteranId;

            if (mysql_stmt_bind_param(updateStmt.get(), p) != 0 ||
                mysql_stmt_execute(updateStmt.get()) != 0) {
                error = mysql_stmt_error(updateStmt.get());
                mysql_rollback(conn.get());
                return false;
            }
        }

        // Insert new active SOS log
        const char* insertSql =
            "INSERT INTO sos_logs (veteran_id, latitude, longitude, status) "
            "VALUES (?, ?, ?, 'active')";
        {
            StmtGuard insertStmt(mysql_stmt_init(conn.get()));
            if (!insertStmt.get() ||
                mysql_stmt_prepare(insertStmt.get(), insertSql, static_cast<unsigned long>(std::strlen(insertSql))) != 0) {
                error = insertStmt.get() ? mysql_stmt_error(insertStmt.get()) : mysql_error(conn.get());
                mysql_rollback(conn.get());
                return false;
            }
            MYSQL_BIND p[3];
            std::memset(p, 0, sizeof(p));
            double latVal = lat;
            double lngVal = lng;

            p[0].buffer_type = MYSQL_TYPE_LONGLONG;
            p[0].buffer = &veteranId;
            p[1].buffer_type = MYSQL_TYPE_DOUBLE;
            p[1].buffer = &latVal;
            p[2].buffer_type = MYSQL_TYPE_DOUBLE;
            p[2].buffer = &lngVal;

            if (mysql_stmt_bind_param(insertStmt.get(), p) != 0 ||
                mysql_stmt_execute(insertStmt.get()) != 0) {
                error = mysql_stmt_error(insertStmt.get());
                mysql_rollback(conn.get());
                return false;
            }
        }

        if (mysql_commit(conn.get()) != 0) {
            error = mysql_error(conn.get());
            mysql_rollback(conn.get());
            return false;
        }
        return true;
    }

    bool getDashboardStatus(const std::string& email,
                            DashboardAlert& alert,
                            std::string& error) override {
        alert = DashboardAlert{};
        ThreadGuard tg;
        ConnGuard conn(openConnection(error));
        if (!conn.get()) return false;

        const char* sql =
            "SELECT a.first_name, a.last_name, a.blood_group, "
            "       CAST(a.latitude AS DOUBLE), CAST(a.longitude AS DOUBLE), "
            "       DATE_FORMAT(a.scanned_at, '%Y-%m-%d %H:%i:%s') "
            "FROM active_emergency_dispatch a "
            "JOIN users u ON a.veteran_id = u.user_id "
            "WHERE u.email = ? "
            "ORDER BY a.scanned_at DESC LIMIT 1";

        StmtGuard stmt(mysql_stmt_init(conn.get()));
        if (!stmt.get() ||
            mysql_stmt_prepare(stmt.get(), sql, static_cast<unsigned long>(std::strlen(sql))) != 0) {
            error = stmt.get() ? mysql_stmt_error(stmt.get()) : mysql_error(conn.get());
            return false;
        }

        MYSQL_BIND params[1];
        std::memset(params, 0, sizeof(params));
        unsigned long emailLen = 0;
        bindStringParam(params[0], email, emailLen);

        if (mysql_stmt_bind_param(stmt.get(), params) != 0 ||
            mysql_stmt_execute(stmt.get()) != 0) {
            error = mysql_stmt_error(stmt.get());
            return false;
        }

        char firstBuf[256] = {0};
        char lastBuf[256] = {0};
        char bloodBuf[64] = {0};
        double latVal = 0.0;
        double lngVal = 0.0;
        char timeBuf[64] = {0};
        unsigned long outLens[6] = {0};
        MysqlBool isNulls[6] = {0};

        MYSQL_BIND results[6];
        std::memset(results, 0, sizeof(results));
        bindStringResult(results[0], firstBuf, sizeof(firstBuf), outLens[0], isNulls[0]);
        bindStringResult(results[1], lastBuf, sizeof(lastBuf), outLens[1], isNulls[1]);
        bindStringResult(results[2], bloodBuf, sizeof(bloodBuf), outLens[2], isNulls[2]);

        results[3].buffer_type = MYSQL_TYPE_DOUBLE;
        results[3].buffer = &latVal;
        results[3].is_null = &isNulls[3];

        results[4].buffer_type = MYSQL_TYPE_DOUBLE;
        results[4].buffer = &lngVal;
        results[4].is_null = &isNulls[4];

        bindStringResult(results[5], timeBuf, sizeof(timeBuf), outLens[5], isNulls[5]);

        if (mysql_stmt_bind_result(stmt.get(), results) != 0 ||
            mysql_stmt_store_result(stmt.get()) != 0) {
            error = mysql_stmt_error(stmt.get());
            return false;
        }

        int fetchStatus = mysql_stmt_fetch(stmt.get());
        if (fetchStatus == 0 || fetchStatus == MYSQL_DATA_TRUNCATED) {
            alert.found = true;
            alert.first_name = extractString(firstBuf, sizeof(firstBuf), outLens[0], isNulls[0]);
            alert.last_name  = extractString(lastBuf, sizeof(lastBuf), outLens[1], isNulls[1]);
            alert.blood_group = isNulls[2] ? "Unknown" : extractString(bloodBuf, sizeof(bloodBuf), outLens[2], isNulls[2]);
            alert.lat = isNulls[3] ? 20.0059 : latVal;
            alert.lng = isNulls[4] ? 73.7602 : lngVal;
            alert.latest_scan_time = extractString(timeBuf, sizeof(timeBuf), outLens[5], isNulls[5]);
            return true;
        }
        if (fetchStatus == MYSQL_NO_DATA) {
            alert.found = false;
            return true;
        }

        error = mysql_stmt_error(stmt.get());
        return false;
    }

    bool resolveSos(const std::string& email, std::string& error) override {
        ThreadGuard tg;
        ConnGuard conn(openConnection(error));
        if (!conn.get()) return false;

        if (mysql_query(conn.get(), "START TRANSACTION") != 0) {
            error = mysql_error(conn.get());
            return false;
        }

        long long veteranId = 0;
        bool found = false;
        if (!findUserIdByEmail(conn.get(), email, found, veteranId, error)) {
            mysql_rollback(conn.get());
            return false;
        }

        if (found) {
            const char* updateSql =
                "UPDATE sos_logs SET status = 'resolved' WHERE veteran_id = ? AND status = 'active'";
            StmtGuard stmt(mysql_stmt_init(conn.get()));
            if (!stmt.get() ||
                mysql_stmt_prepare(stmt.get(), updateSql, static_cast<unsigned long>(std::strlen(updateSql))) != 0) {
                error = stmt.get() ? mysql_stmt_error(stmt.get()) : mysql_error(conn.get());
                mysql_rollback(conn.get());
                return false;
            }
            MYSQL_BIND p[1];
            std::memset(p, 0, sizeof(p));
            p[0].buffer_type = MYSQL_TYPE_LONGLONG;
            p[0].buffer = &veteranId;

            if (mysql_stmt_bind_param(stmt.get(), p) != 0 ||
                mysql_stmt_execute(stmt.get()) != 0) {
                error = mysql_stmt_error(stmt.get());
                mysql_rollback(conn.get());
                return false;
            }
        }

        if (mysql_commit(conn.get()) != 0) {
            error = mysql_error(conn.get());
            mysql_rollback(conn.get());
            return false;
        }
        return true;
    }

private:
    DbConfig config_;

    struct ThreadGuard {
        ThreadGuard() { mysql_thread_init(); }
        ~ThreadGuard() { mysql_thread_end(); }
    };

    struct ConnGuard {
        MYSQL* ptr;
        explicit ConnGuard(MYSQL* p) : ptr(p) {}
        ~ConnGuard() {
            if (ptr) mysql_close(ptr);
        }
        MYSQL* get() const { return ptr; }
    };

    struct StmtGuard {
        MYSQL_STMT* ptr;
        explicit StmtGuard(MYSQL_STMT* p) : ptr(p) {}
        ~StmtGuard() {
            if (ptr) {
                mysql_stmt_free_result(ptr);
                mysql_stmt_close(ptr);
            }
        }
        MYSQL_STMT* get() const { return ptr; }
    };

    MYSQL* openConnection(std::string& error) const {
        MYSQL* conn = mysql_init(nullptr);
        if (!conn) {
            error = "mysql_init() failed";
            return nullptr;
        }
        unsigned int timeoutSec = 5;
        mysql_options(conn, MYSQL_OPT_CONNECT_TIMEOUT, &timeoutSec);
        mysql_options(conn, MYSQL_SET_CHARSET_NAME, "utf8mb4");

        if (!mysql_real_connect(conn,
                                config_.host.c_str(),
                                config_.user.c_str(),
                                config_.password.c_str(),
                                config_.database.c_str(),
                                config_.port,
                                nullptr,
                                0)) {
            error = mysql_error(conn);
            mysql_close(conn);
            return nullptr;
        }
        return conn;
    }

    static void bindStringParam(MYSQL_BIND& bind, const std::string& str, unsigned long& lenOut) {
        lenOut = static_cast<unsigned long>(str.size());
        bind.buffer_type = MYSQL_TYPE_STRING;
        bind.buffer = const_cast<char*>(str.c_str());
        bind.buffer_length = lenOut;
        bind.length = &lenOut;
    }

    static void bindOptionalStringParam(MYSQL_BIND& bind, bool present, const std::string& str, unsigned long& lenOut) {
        if (present) {
            bindStringParam(bind, str, lenOut);
        } else {
            bind.buffer_type = MYSQL_TYPE_NULL;
        }
    }

    static void bindStringResult(MYSQL_BIND& bind, char* buf, size_t bufSize, unsigned long& lenOut, MysqlBool& isNull) {
        bind.buffer_type = MYSQL_TYPE_STRING;
        bind.buffer = buf;
        bind.buffer_length = static_cast<unsigned long>(bufSize);
        bind.length = &lenOut;
        bind.is_null = &isNull;
    }

    static std::string extractString(const char* buf, size_t bufSize, unsigned long actualLen, MysqlBool isNull) {
        if (isNull) return "";
        size_t safeLen = std::min(static_cast<size_t>(actualLen), bufSize > 0 ? bufSize - 1 : 0);
        return std::string(buf, safeLen);
    }

    bool findUserIdByEmail(MYSQL* conn,
                           const std::string& email,
                           bool& found,
                           long long& userIdOut,
                           std::string& error) const {
        found = false;
        const char* sql = "SELECT user_id FROM users WHERE email = ? LIMIT 1";
        StmtGuard stmt(mysql_stmt_init(conn));
        if (!stmt.get() ||
            mysql_stmt_prepare(stmt.get(), sql, static_cast<unsigned long>(std::strlen(sql))) != 0) {
            error = stmt.get() ? mysql_stmt_error(stmt.get()) : mysql_error(conn);
            return false;
        }

        MYSQL_BIND params[1];
        std::memset(params, 0, sizeof(params));
        unsigned long emailLen = 0;
        bindStringParam(params[0], email, emailLen);

        if (mysql_stmt_bind_param(stmt.get(), params) != 0 ||
            mysql_stmt_execute(stmt.get()) != 0) {
            error = mysql_stmt_error(stmt.get());
            return false;
        }

        long long idVal = 0;
        MysqlBool isNull = 0;
        MYSQL_BIND resBind[1];
        std::memset(resBind, 0, sizeof(resBind));
        resBind[0].buffer_type = MYSQL_TYPE_LONGLONG;
        resBind[0].buffer = &idVal;
        resBind[0].is_null = &isNull;

        if (mysql_stmt_bind_result(stmt.get(), resBind) != 0 ||
            mysql_stmt_store_result(stmt.get()) != 0) {
            error = mysql_stmt_error(stmt.get());
            return false;
        }

        int fetchStatus = mysql_stmt_fetch(stmt.get());
        if (fetchStatus == 0 || fetchStatus == MYSQL_DATA_TRUNCATED) {
            if (!isNull) {
                found = true;
                userIdOut = idVal;
            }
            return true;
        }
        if (fetchStatus == MYSQL_NO_DATA) {
            found = false;
            return true;
        }

        error = mysql_stmt_error(stmt.get());
        return false;
    }
};

using ActiveMySQLDatabase = MySQLDatabase;

#endif // VRIDHAMITRA_MYSQL_CLI / VRIDHAMITRA_NO_MYSQL

} // namespace vridhamitra

#endif // VRIDHAMITRA_DATABASE_HPP
