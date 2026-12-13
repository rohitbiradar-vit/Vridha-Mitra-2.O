#ifndef VRIDHAMITRA_HTTP_SERVER_HPP
#define VRIDHAMITRA_HTTP_SERVER_HPP

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <windows.h>
  #include <process.h>
  typedef SOCKET SocketHandle;
  static const SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
  #include <arpa/inet.h>
  #include <csignal>
  #include <netinet/in.h>
  #include <sys/socket.h>
  #include <sys/time.h>
  #include <unistd.h>
  #include <thread>
  typedef int SocketHandle;
  static const SocketHandle kInvalidSocket = -1;
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "json.hpp"

namespace vridhamitra {

struct HttpRequest {
    std::string method;
    std::string path;
    std::string path_param;
    std::string raw_query;
    std::string client_ip;
    std::unordered_map<std::string, std::string> query_params;
    std::unordered_map<std::string, std::string> headers; // lowercased keys
    std::string body;

    std::string getQueryParam(const std::string& key, const std::string& defaultVal = "") const {
        auto it = query_params.find(key);
        return it != query_params.end() ? it->second : defaultVal;
    }

    bool hasQueryParam(const std::string& key) const {
        return query_params.find(key) != query_params.end();
    }

    std::string getHeader(const std::string& key) const {
        std::string lower = key;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        auto it = headers.find(lower);
        return it != headers.end() ? it->second : "";
    }
};

struct HttpResponse {
    int status = 200;
    std::string content_type = "application/json; charset=utf-8";
    std::map<std::string, std::string> headers;
    std::string body;

    void setJson(int statusCode, const JsonValue& json) {
        status = statusCode;
        content_type = "application/json; charset=utf-8";
        body = json.dump();
    }

    void setText(int statusCode, const std::string& text, const std::string& mime = "text/plain; charset=utf-8") {
        status = statusCode;
        content_type = mime;
        body = text;
    }
};

using RouteHandler = std::function<void(const HttpRequest&, HttpResponse&)>;

class HttpServer {
public:
    HttpServer() : listen_sock_(kInvalidSocket), running_(false), bound_port_(0) {
#ifdef _WIN32
        WSADATA wsaData;
        wsa_ok_ = (WSAStartup(MAKEWORD(2, 2), &wsaData) == 0);
#else
        std::signal(SIGPIPE, SIG_IGN);
#endif
    }

    ~HttpServer() {
        stop();
#ifdef _WIN32
        if (wsa_ok_) {
            WSACleanup();
        }
#endif
    }

    HttpServer(const HttpServer&) = delete;
    HttpServer& operator=(const HttpServer&) = delete;

    void route(const std::string& method, const std::string& path, RouteHandler handler) {
        routes_[method + " " + path] = std::move(handler);
    }

    void get(const std::string& path, RouteHandler handler) {
        route("GET", path, std::move(handler));
    }

    void post(const std::string& path, RouteHandler handler) {
        route("POST", path, std::move(handler));
    }

    void put(const std::string& path, RouteHandler handler) {
        route("PUT", path, std::move(handler));
    }

    void del(const std::string& path, RouteHandler handler) {
        route("DELETE", path, std::move(handler));
    }

    void addPrefixRoute(const std::string& method, const std::string& prefix, RouteHandler handler) {
        prefix_routes_.push_back(PrefixRoute{method, prefix, std::move(handler)});
    }

    void setStaticDir(const std::string& dir) {
        static_dir_ = dir;
        while (!static_dir_.empty() && (static_dir_.back() == '/' || static_dir_.back() == '\\')) {
            static_dir_.pop_back();
        }
    }

    int boundPort() const { return bound_port_; }

    bool serveStaticPath(const std::string& relPath, HttpResponse& res, bool headOnly = false) const {
        if (static_dir_.empty()) return false;
        if (relPath.find("..") != std::string::npos ||
            relPath.find('\\') != std::string::npos ||
            relPath.find('\0') != std::string::npos ||
            relPath.find("/.") != std::string::npos ||
            relPath.compare(0, 9, "/backend/") == 0 ||
            relPath == "/backend" ||
            relPath.compare(0, 6, "/data/") == 0 ||
            relPath == "/data" ||
            relPath.compare(0, 12, "/migrations/") == 0 ||
            relPath == "/migrations") {
            return false;
        }
        std::string fullPath = static_dir_ + relPath;
        std::ifstream ifs(fullPath.c_str(), std::ios::binary | std::ios::ate);
        if (!ifs.is_open()) return false;

        std::streamsize size = ifs.tellg();
        if (size < 0) return false;
        ifs.seekg(0, std::ios::beg);

        std::string content(static_cast<size_t>(size), '\0');
        if (size > 0 && !ifs.read(&content[0], size)) return false;

        res.status = 200;
        res.content_type = mimeTypeForPath(relPath);
        res.body = headOnly ? "" : std::move(content);
        if (headOnly) {
            res.headers["Content-Length"] = std::to_string(size);
        }
        return true;
    }

    bool bindAndListen(const std::string& host, int port, std::string& error) {
#ifdef _WIN32
        if (!wsa_ok_) {
            error = "WSAStartup failed";
            return false;
        }
#endif
        listen_sock_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (listen_sock_ == kInvalidSocket) {
            error = "Failed to create listening socket";
            return false;
        }

        int opt = 1;
        ::setsockopt(listen_sock_, SOL_SOCKET, SO_REUSEADDR,
                     reinterpret_cast<const char*>(&opt), sizeof(opt));

        sockaddr_in addr;
        std::memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port));

        if (host.empty() || host == "0.0.0.0") {
            addr.sin_addr.s_addr = INADDR_ANY;
        } else {
            addr.sin_addr.s_addr = ::inet_addr(host.c_str());
            if (addr.sin_addr.s_addr == INADDR_NONE) {
                closeSocket(listen_sock_);
                listen_sock_ = kInvalidSocket;
                error = "Invalid bind IP address: " + host;
                return false;
            }
        }

        if (::bind(listen_sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            closeSocket(listen_sock_);
            listen_sock_ = kInvalidSocket;
            error = "Failed to bind to " + host + ":" + std::to_string(port) + " (port may already be in use)";
            return false;
        }

        if (::listen(listen_sock_, 64) != 0) {
            closeSocket(listen_sock_);
            listen_sock_ = kInvalidSocket;
            error = "Failed to listen on socket";
            return false;
        }

        sockaddr_in actual;
        socklen_t actualLen = sizeof(actual);
        if (::getsockname(listen_sock_, reinterpret_cast<sockaddr*>(&actual), &actualLen) == 0) {
            bound_port_ = ntohs(actual.sin_port);
        } else {
            bound_port_ = port;
        }

        running_.store(true);
        return true;
    }

    void serveLoop() {
        while (running_.load()) {
            sockaddr_in clientAddr;
            socklen_t clientLen = sizeof(clientAddr);
            SocketHandle clientSock = ::accept(listen_sock_,
                                               reinterpret_cast<sockaddr*>(&clientAddr),
                                               &clientLen);
            if (clientSock == kInvalidSocket) {
                if (!running_.load()) break;
                continue;
            }

            dispatchClient(clientSock, ::inet_ntoa(clientAddr.sin_addr));
        }
    }

    bool listen(const std::string& host, int port, std::string& error) {
        if (!bindAndListen(host, port, error)) {
            return false;
        }
        serveLoop();
        return true;
    }

    void stop() {
        running_.store(false);
        if (listen_sock_ != kInvalidSocket) {
            SocketHandle s = listen_sock_;
            listen_sock_ = kInvalidSocket;
            closeSocket(s);
        }
    }

    static std::string urlDecode(const std::string& input, bool plusAsSpace = true) {
        std::string out;
        out.reserve(input.size());
        for (size_t i = 0; i < input.size(); ++i) {
            if (input[i] == '%' && i + 2 < input.size()) {
                int hi = hexVal(input[i + 1]);
                int lo = hexVal(input[i + 2]);
                if (hi >= 0 && lo >= 0) {
                    out.push_back(static_cast<char>((hi << 4) | lo));
                    i += 2;
                    continue;
                }
            } else if (plusAsSpace && input[i] == '+') {
                out.push_back(' ');
                continue;
            }
            out.push_back(input[i]);
        }
        return out;
    }

private:
    static constexpr size_t kMaxHeaderBytes = 64 * 1024;
    static constexpr size_t kMaxBodyBytes = 4 * 1024 * 1024;

    struct PrefixRoute {
        std::string method;
        std::string prefix;
        RouteHandler handler;
    };

    SocketHandle listen_sock_;
    std::atomic<bool> running_;
    int bound_port_;
    std::string static_dir_;
    std::unordered_map<std::string, RouteHandler> routes_;
    std::vector<PrefixRoute> prefix_routes_;
#ifdef _WIN32
    bool wsa_ok_ = false;
#endif

    struct ClientTask {
        HttpServer* server;
        SocketHandle sock;
        std::string client_ip;
    };

#ifdef _WIN32
    static unsigned __stdcall clientThreadEntry(void* arg) {
        ClientTask* task = static_cast<ClientTask*>(arg);
        task->server->handleClient(task->sock, task->client_ip);
        delete task;
        return 0;
    }
#endif

    void dispatchClient(SocketHandle clientSock, const char* ipCStr) {
        std::string ip = ipCStr ? std::string(ipCStr) : "127.0.0.1";
#ifdef _WIN32
        ClientTask* task = new ClientTask{this, clientSock, ip};
        uintptr_t h = _beginthreadex(nullptr, 0, &HttpServer::clientThreadEntry, task, 0, nullptr);
        if (h == 0) {
            delete task;
            handleClient(clientSock, ip);
        } else {
            CloseHandle(reinterpret_cast<HANDLE>(h));
        }
#else
        std::thread([this, clientSock, ip]() {
            this->handleClient(clientSock, ip);
        }).detach();
#endif
    }

    static void closeSocket(SocketHandle s) {
#ifdef _WIN32
        ::closesocket(s);
#else
        ::close(s);
#endif
    }

    static int hexVal(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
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

    static const char* statusText(int code) {
        switch (code) {
            case 200: return "OK";
            case 201: return "Created";
            case 204: return "No Content";
            case 400: return "Bad Request";
            case 401: return "Unauthorized";
            case 403: return "Forbidden";
            case 404: return "Not Found";
            case 405: return "Method Not Allowed";
            case 409: return "Conflict";
            case 413: return "Payload Too Large";
            case 429: return "Too Many Requests";
            case 500: return "Internal Server Error";
            default:  return "OK";
        }
    }

    static std::string mimeTypeForPath(const std::string& path) {
        size_t dot = path.find_last_of('.');
        if (dot == std::string::npos) return "application/octet-stream";
        std::string ext = path.substr(dot);
        std::transform(ext.begin(), ext.end(), ext.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
        if (ext == ".css")  return "text/css; charset=utf-8";
        if (ext == ".js")   return "application/javascript; charset=utf-8";
        if (ext == ".json") return "application/json; charset=utf-8";
        if (ext == ".png")  return "image/png";
        if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
        if (ext == ".gif")  return "image/gif";
        if (ext == ".svg")  return "image/svg+xml";
        if (ext == ".ico")  return "image/x-icon";
        if (ext == ".pdf")  return "application/pdf";
        if (ext == ".txt")  return "text/plain; charset=utf-8";
        return "application/octet-stream";
    }

    static void parseQueryString(const std::string& query,
                                 std::unordered_map<std::string, std::string>& out) {
        size_t start = 0;
        while (start < query.size()) {
            size_t amp = query.find('&', start);
            if (amp == std::string::npos) amp = query.size();
            std::string pair = query.substr(start, amp - start);
            if (!pair.empty()) {
                size_t eq = pair.find('=');
                if (eq == std::string::npos) {
                    out[urlDecode(pair, true)] = "";
                } else {
                    std::string k = urlDecode(pair.substr(0, eq), true);
                    std::string v = urlDecode(pair.substr(eq + 1), true);
                    out[k] = v;
                }
            }
            start = amp + 1;
        }
    }

    bool readRequest(SocketHandle sock, HttpRequest& req, int& errorStatus) {
        errorStatus = 400;
        std::string buffer;
        buffer.reserve(4096);
        char chunk[4096];
        size_t headerEnd = std::string::npos;

        while (headerEnd == std::string::npos) {
            int n = static_cast<int>(::recv(sock, chunk, sizeof(chunk), 0));
            if (n <= 0) return false;
            buffer.append(chunk, static_cast<size_t>(n));
            headerEnd = buffer.find("\r\n\r\n");
            if (buffer.size() > kMaxHeaderBytes && headerEnd == std::string::npos) {
                errorStatus = 413;
                return false;
            }
        }

        std::string headerPart = buffer.substr(0, headerEnd);
        std::string remaining = buffer.substr(headerEnd + 4);

        size_t firstLineEnd = headerPart.find("\r\n");
        std::string requestLine = (firstLineEnd == std::string::npos)
                                      ? headerPart
                                      : headerPart.substr(0, firstLineEnd);

        std::istringstream rl(requestLine);
        std::string target, version;
        if (!(rl >> req.method >> target >> version)) {
            return false;
        }

        size_t qPos = target.find('?');
        if (qPos != std::string::npos) {
            req.path = urlDecode(target.substr(0, qPos), false);
            req.raw_query = target.substr(qPos + 1);
            parseQueryString(req.raw_query, req.query_params);
        } else {
            req.path = urlDecode(target, false);
        }

        if (firstLineEnd != std::string::npos) {
            size_t pos = firstLineEnd + 2;
            while (pos < headerPart.size()) {
                size_t lineEnd = headerPart.find("\r\n", pos);
                if (lineEnd == std::string::npos) lineEnd = headerPart.size();
                std::string line = headerPart.substr(pos, lineEnd - pos);
                size_t colon = line.find(':');
                if (colon != std::string::npos) {
                    std::string key = trim(line.substr(0, colon));
                    std::transform(key.begin(), key.end(), key.begin(),
                                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    std::string val = trim(line.substr(colon + 1));
                    req.headers[key] = val;
                }
                pos = lineEnd + 2;
            }
        }

        size_t contentLength = 0;
        std::string clHeader = req.getHeader("content-length");
        if (!clHeader.empty()) {
            char* endptr = nullptr;
            unsigned long long parsed = std::strtoull(clHeader.c_str(), &endptr, 10);
            if (endptr == clHeader.c_str() || *endptr != '\0') {
                return false;
            }
            if (parsed > kMaxBodyBytes) {
                errorStatus = 413;
                return false;
            }
            contentLength = static_cast<size_t>(parsed);
        }

        req.body = std::move(remaining);
        while (req.body.size() < contentLength) {
            size_t toRead = std::min(sizeof(chunk), contentLength - req.body.size());
            int n = static_cast<int>(::recv(sock, chunk, static_cast<int>(toRead), 0));
            if (n <= 0) break;
            req.body.append(chunk, static_cast<size_t>(n));
        }
        if (req.body.size() > contentLength && contentLength > 0) {
            req.body.resize(contentLength);
        }

        return true;
    }

    bool tryServeStatic(const HttpRequest& req, HttpResponse& res) const {
        if (static_dir_.empty() || (req.method != "GET" && req.method != "HEAD")) {
            return false;
        }
        std::string relPath = req.path;
        if (relPath.empty() || relPath == "/") {
            relPath = "/index.html";
        }
        // Prevent path traversal and access to hidden/backend source files
        if (relPath.find("..") != std::string::npos ||
            relPath.find('\\') != std::string::npos ||
            relPath.find('\0') != std::string::npos ||
            relPath.find("/.") != std::string::npos ||
            relPath.compare(0, 9, "/backend/") == 0 ||
            relPath == "/backend" ||
            relPath.compare(0, 6, "/data/") == 0 ||
            relPath == "/data" ||
            relPath.compare(0, 12, "/migrations/") == 0 ||
            relPath == "/migrations") {
            return false;
        }

        std::string fullPath = static_dir_ + relPath;
        std::ifstream ifs(fullPath.c_str(), std::ios::binary | std::ios::ate);
        if (!ifs.is_open()) {
            return false;
        }

        std::streamsize size = ifs.tellg();
        if (size < 0) return false;
        ifs.seekg(0, std::ios::beg);

        std::string content(static_cast<size_t>(size), '\0');
        if (size > 0 && !ifs.read(&content[0], size)) {
            return false;
        }

        res.status = 200;
        res.content_type = mimeTypeForPath(relPath);
        res.body = (req.method == "HEAD") ? "" : std::move(content);
        if (req.method == "HEAD") {
            res.headers["Content-Length"] = std::to_string(size);
        }
        return true;
    }

    static bool sendAll(SocketHandle sock, const char* data, size_t len) {
        size_t sent = 0;
        while (sent < len) {
            int n = static_cast<int>(::send(sock, data + sent, static_cast<int>(len - sent), 0));
            if (n <= 0) return false;
            sent += static_cast<size_t>(n);
        }
        return true;
    }

    void sendResponse(SocketHandle sock, const HttpResponse& res) {
        std::ostringstream oss;
        oss << "HTTP/1.1 " << res.status << " " << statusText(res.status) << "\r\n";
        oss << "Access-Control-Allow-Origin: *\r\n";
        oss << "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n";
        oss << "Access-Control-Allow-Headers: Content-Type, Authorization\r\n";
        oss << "Access-Control-Allow-Credentials: true\r\n";
        if (!res.content_type.empty() && res.status != 204) {
            oss << "Content-Type: " << res.content_type << "\r\n";
        }
        bool hasExplicitLength = false;
        for (const auto& kv : res.headers) {
            if (kv.first == "Content-Length") hasExplicitLength = true;
            oss << kv.first << ": " << kv.second << "\r\n";
        }
        if (!hasExplicitLength) {
            oss << "Content-Length: " << res.body.size() << "\r\n";
        }
        oss << "Connection: close\r\n\r\n";

        std::string headerStr = oss.str();
        if (sendAll(sock, headerStr.data(), headerStr.size()) && !res.body.empty()) {
            sendAll(sock, res.body.data(), res.body.size());
        }
    }

    void handleClient(SocketHandle clientSock, const std::string& clientIp) {
#ifdef _WIN32
        DWORD timeoutMs = 5000;
        ::setsockopt(clientSock, SOL_SOCKET, SO_RCVTIMEO,
                     reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
        ::setsockopt(clientSock, SOL_SOCKET, SO_SNDTIMEO,
                     reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
#else
        timeval tv;
        tv.tv_sec = 5;
        tv.tv_usec = 0;
        ::setsockopt(clientSock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        ::setsockopt(clientSock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif

        HttpRequest req;
        req.client_ip = clientIp;
        int parseErrorStatus = 400;
        if (!readRequest(clientSock, req, parseErrorStatus)) {
            closeSocket(clientSock);
            return;
        }

        HttpResponse res;
        if (req.method == "OPTIONS") {
            res.status = 204;
            res.content_type = "";
            res.body = "";
            sendResponse(clientSock, res);
            closeSocket(clientSock);
            return;
        }

        std::string routeKey = req.method + " " + req.path;
        auto it = routes_.find(routeKey);
        RouteHandler matchedPrefix;
        if (it == routes_.end()) {
            for (size_t i = 0; i < prefix_routes_.size(); ++i) {
                const PrefixRoute& pr = prefix_routes_[i];
                if (pr.method == req.method &&
                    req.path.size() > pr.prefix.size() &&
                    req.path.compare(0, pr.prefix.size(), pr.prefix) == 0) {
                    req.path_param = req.path.substr(pr.prefix.size());
                    matchedPrefix = pr.handler;
                    break;
                }
            }
        }

        if (it != routes_.end() || matchedPrefix) {
            try {
                if (it != routes_.end()) {
                    it->second(req, res);
                } else {
                    matchedPrefix(req, res);
                }
            } catch (const std::exception& ex) {
                JsonValue err = JsonValue::object();
                err["detail"] = std::string(ex.what());
                res.setJson(500, err);
            } catch (...) {
                JsonValue err = JsonValue::object();
                err["detail"] = "Internal server error";
                res.setJson(500, err);
            }
        } else if (!tryServeStatic(req, res)) {
            JsonValue err = JsonValue::object();
            err["detail"] = "Not Found";
            res.setJson(404, err);
        }

        sendResponse(clientSock, res);
        closeSocket(clientSock);
    }
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_HTTP_SERVER_HPP
