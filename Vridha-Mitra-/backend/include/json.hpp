#ifndef VRIDHAMITRA_JSON_HPP
#define VRIDHAMITRA_JSON_HPP

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace vridhamitra {

class JsonValue {
public:
    enum class Type {
        Null,
        Bool,
        Int,
        Double,
        String,
        Array,
        Object
    };

    JsonValue() : type_(Type::Null), bool_val_(false), int_val_(0), double_val_(0.0) {}
    JsonValue(std::nullptr_t) : type_(Type::Null), bool_val_(false), int_val_(0), double_val_(0.0) {}
    JsonValue(bool b) : type_(Type::Bool), bool_val_(b), int_val_(0), double_val_(0.0) {}
    JsonValue(int v) : type_(Type::Int), bool_val_(false), int_val_(v), double_val_(0.0) {}
    JsonValue(int64_t v) : type_(Type::Int), bool_val_(false), int_val_(v), double_val_(0.0) {}
    JsonValue(double v) : type_(Type::Double), bool_val_(false), int_val_(0), double_val_(v) {}
    JsonValue(const char* s) : type_(Type::String), bool_val_(false), int_val_(0), double_val_(0.0), str_val_(s ? s : "") {}
    JsonValue(const std::string& s) : type_(Type::String), bool_val_(false), int_val_(0), double_val_(0.0), str_val_(s) {}
    JsonValue(std::string&& s) : type_(Type::String), bool_val_(false), int_val_(0), double_val_(0.0), str_val_(std::move(s)) {}

    static JsonValue object() {
        JsonValue v;
        v.type_ = Type::Object;
        return v;
    }

    static JsonValue array() {
        JsonValue v;
        v.type_ = Type::Array;
        return v;
    }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isInt() const { return type_ == Type::Int; }
    bool isDouble() const { return type_ == Type::Double; }
    bool isNumber() const { return type_ == Type::Int || type_ == Type::Double; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    bool asBool() const { return bool_val_; }
    int64_t asInt() const { return type_ == Type::Int ? int_val_ : static_cast<int64_t>(double_val_); }
    double asDouble() const { return type_ == Type::Double ? double_val_ : static_cast<double>(int_val_); }
    const std::string& asString() const { return str_val_; }
    const std::vector<JsonValue>& asArray() const { return array_val_; }
    const std::map<std::string, JsonValue>& asObject() const { return object_val_; }

    JsonValue& operator[](const std::string& key) {
        if (type_ != Type::Object) {
            type_ = Type::Object;
            object_val_.clear();
        }
        return object_val_[key];
    }

    void push_back(const JsonValue& val) {
        if (type_ != Type::Array) {
            type_ = Type::Array;
            array_val_.clear();
        }
        array_val_.push_back(val);
    }

    bool has(const std::string& key) const {
        return type_ == Type::Object && object_val_.find(key) != object_val_.end();
    }

    const JsonValue* get(const std::string& key) const {
        if (type_ != Type::Object) return nullptr;
        auto it = object_val_.find(key);
        if (it == object_val_.end()) return nullptr;
        return &(it->second);
    }

    bool getRequiredString(const std::string& key, std::string& out) const {
        const JsonValue* v = get(key);
        if (!v || !v->isString()) return false;
        out = v->asString();
        return true;
    }

    bool getOptionalString(const std::string& key, std::string& out) const {
        const JsonValue* v = get(key);
        if (!v || v->isNull()) return false;
        if (v->isString()) {
            if (v->asString().empty()) return false;
            out = v->asString();
            return true;
        }
        if (v->isInt()) {
            out = std::to_string(v->asInt());
            return true;
        }
        return false;
    }

    // Coerces integer or numeric string (e.g. "72" from HTML <input type="number">)
    bool getOptionalInt(const std::string& key, int& out, bool& invalidFormat) const {
        invalidFormat = false;
        const JsonValue* v = get(key);
        if (!v || v->isNull()) return false;
        if (v->isInt()) {
            out = static_cast<int>(v->asInt());
            return true;
        }
        if (v->isDouble()) {
            out = static_cast<int>(v->asDouble());
            return true;
        }
        if (v->isString()) {
            const std::string& s = v->asString();
            if (s.empty()) return false;
            char* endptr = nullptr;
            long val = std::strtol(s.c_str(), &endptr, 10);
            if (endptr == s.c_str() || *endptr != '\0') {
                invalidFormat = true;
                return false;
            }
            out = static_cast<int>(val);
            return true;
        }
        invalidFormat = true;
        return false;
    }

    bool getRequiredDouble(const std::string& key, double& out) const {
        const JsonValue* v = get(key);
        if (!v || v->isNull()) return false;
        if (v->isNumber()) {
            out = v->asDouble();
            return std::isfinite(out);
        }
        if (v->isString() && !v->asString().empty()) {
            char* endptr = nullptr;
            double val = std::strtod(v->asString().c_str(), &endptr);
            if (endptr != v->asString().c_str() && *endptr == '\0' && std::isfinite(val)) {
                out = val;
                return true;
            }
        }
        return false;
    }

    std::string dump() const {
        std::ostringstream oss;
        serialize(oss);
        return oss.str();
    }

    static bool parse(const std::string& text, JsonValue& out, std::string& error) {
        Parser p(text);
        p.skipWhitespace();
        if (!p.parseValue(out, error)) {
            return false;
        }
        p.skipWhitespace();
        if (!p.eof()) {
            error = "Unexpected trailing characters in JSON";
            return false;
        }
        return true;
    }

private:
    Type type_;
    bool bool_val_;
    int64_t int_val_;
    double double_val_;
    std::string str_val_;
    std::vector<JsonValue> array_val_;
    std::map<std::string, JsonValue> object_val_;

    static void escapeString(std::ostringstream& oss, const std::string& s) {
        oss << '"';
        for (unsigned char c : s) {
            switch (c) {
                case '"':  oss << "\\\""; break;
                case '\\': oss << "\\\\"; break;
                case '\b': oss << "\\b";  break;
                case '\f': oss << "\\f";  break;
                case '\n': oss << "\\n";  break;
                case '\r': oss << "\\r";  break;
                case '\t': oss << "\\t";  break;
                default:
                    if (c < 0x20) {
                        oss << "\\u00"
                            << std::hex << std::setw(2) << std::setfill('0')
                            << static_cast<int>(c) << std::dec;
                    } else {
                        oss << static_cast<char>(c);
                    }
                    break;
            }
        }
        oss << '"';
    }

    void serialize(std::ostringstream& oss) const {
        switch (type_) {
            case Type::Null:
                oss << "null";
                break;
            case Type::Bool:
                oss << (bool_val_ ? "true" : "false");
                break;
            case Type::Int:
                oss << int_val_;
                break;
            case Type::Double:
                if (!std::isfinite(double_val_)) {
                    oss << "null";
                } else {
                    std::ostringstream num;
                    num << std::setprecision(12) << double_val_;
                    std::string s = num.str();
                    oss << s;
                }
                break;
            case Type::String:
                escapeString(oss, str_val_);
                break;
            case Type::Array: {
                oss << '[';
                for (size_t i = 0; i < array_val_.size(); ++i) {
                    if (i > 0) oss << ',';
                    array_val_[i].serialize(oss);
                }
                oss << ']';
                break;
            }
            case Type::Object: {
                oss << '{';
                bool first = true;
                for (const auto& kv : object_val_) {
                    if (!first) oss << ',';
                    first = false;
                    escapeString(oss, kv.first);
                    oss << ':';
                    kv.second.serialize(oss);
                }
                oss << '}';
                break;
            }
        }
    }

    class Parser {
    public:
        explicit Parser(const std::string& input) : s_(input), pos_(0) {}

        bool eof() const { return pos_ >= s_.size(); }

        void skipWhitespace() {
            while (pos_ < s_.size() &&
                   (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\n' || s_[pos_] == '\r')) {
                ++pos_;
            }
        }

        bool parseValue(JsonValue& out, std::string& error) {
            skipWhitespace();
            if (eof()) {
                error = "Unexpected end of JSON input";
                return false;
            }
            char c = s_[pos_];
            if (c == '{') return parseObject(out, error);
            if (c == '[') return parseArray(out, error);
            if (c == '"') {
                std::string str;
                if (!parseString(str, error)) return false;
                out = JsonValue(std::move(str));
                return true;
            }
            if (c == 't') return parseLiteral("true", JsonValue(true), out, error);
            if (c == 'f') return parseLiteral("false", JsonValue(false), out, error);
            if (c == 'n') return parseLiteral("null", JsonValue(nullptr), out, error);
            if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
                return parseNumber(out, error);
            }
            error = std::string("Unexpected character in JSON: '") + c + "'";
            return false;
        }

    private:
        const std::string& s_;
        size_t pos_;

        bool parseLiteral(const char* lit, const JsonValue& val, JsonValue& out, std::string& error) {
            size_t len = std::char_traits<char>::length(lit);
            if (s_.compare(pos_, len, lit) == 0) {
                pos_ += len;
                out = val;
                return true;
            }
            error = std::string("Expected literal ") + lit;
            return false;
        }

        static void appendUtf8(std::string& out, uint32_t cp) {
            if (cp <= 0x7F) {
                out.push_back(static_cast<char>(cp));
            } else if (cp <= 0x7FF) {
                out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            } else if (cp <= 0xFFFF) {
                out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            } else {
                out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            }
        }

        bool parseHex4(uint32_t& out) {
            if (pos_ + 4 > s_.size()) return false;
            out = 0;
            for (int i = 0; i < 4; ++i) {
                char c = s_[pos_++];
                out <<= 4;
                if (c >= '0' && c <= '9') out |= static_cast<uint32_t>(c - '0');
                else if (c >= 'a' && c <= 'f') out |= static_cast<uint32_t>(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') out |= static_cast<uint32_t>(c - 'A' + 10);
                else return false;
            }
            return true;
        }

        bool parseString(std::string& out, std::string& error) {
            if (eof() || s_[pos_] != '"') {
                error = "Expected '\"'";
                return false;
            }
            ++pos_;
            out.clear();
            while (!eof()) {
                char c = s_[pos_++];
                if (c == '"') return true;
                if (c == '\\') {
                    if (eof()) {
                        error = "Unterminated escape sequence in JSON string";
                        return false;
                    }
                    char esc = s_[pos_++];
                    switch (esc) {
                        case '"':  out.push_back('"');  break;
                        case '\\': out.push_back('\\'); break;
                        case '/':  out.push_back('/');  break;
                        case 'b':  out.push_back('\b'); break;
                        case 'f':  out.push_back('\f'); break;
                        case 'n':  out.push_back('\n'); break;
                        case 'r':  out.push_back('\r'); break;
                        case 't':  out.push_back('\t'); break;
                        case 'u': {
                            uint32_t cp = 0;
                            if (!parseHex4(cp)) {
                                error = "Invalid \\uXXXX escape in JSON string";
                                return false;
                            }
                            appendUtf8(out, cp);
                            break;
                        }
                        default:
                            error = "Invalid escape character in JSON string";
                            return false;
                    }
                } else {
                    out.push_back(c);
                }
            }
            error = "Unterminated JSON string";
            return false;
        }

        bool parseNumber(JsonValue& out, std::string& error) {
            size_t start = pos_;
            bool isFloat = false;
            if (s_[pos_] == '-') ++pos_;
            if (eof() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                error = "Invalid number in JSON";
                return false;
            }
            while (!eof() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
            if (!eof() && s_[pos_] == '.') {
                isFloat = true;
                ++pos_;
                if (eof() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                    error = "Invalid fractional number in JSON";
                    return false;
                }
                while (!eof() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
            }
            if (!eof() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
                isFloat = true;
                ++pos_;
                if (!eof() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
                if (eof() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
                    error = "Invalid exponent in JSON";
                    return false;
                }
                while (!eof() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
            }
            std::string token = s_.substr(start, pos_ - start);
            if (isFloat) {
                char* endptr = nullptr;
                double d = std::strtod(token.c_str(), &endptr);
                if (endptr == token.c_str() || !std::isfinite(d)) {
                    error = "Number out of range";
                    return false;
                }
                out = JsonValue(d);
            } else {
                char* endptr = nullptr;
                long long v = std::strtoll(token.c_str(), &endptr, 10);
                if (endptr == token.c_str()) {
                    error = "Integer out of range";
                    return false;
                }
                out = JsonValue(static_cast<int64_t>(v));
            }
            return true;
        }

        bool parseArray(JsonValue& out, std::string& error) {
            ++pos_; // '['
            out = JsonValue::array();
            skipWhitespace();
            if (!eof() && s_[pos_] == ']') {
                ++pos_;
                return true;
            }
            while (true) {
                JsonValue elem;
                if (!parseValue(elem, error)) return false;
                out.push_back(elem);
                skipWhitespace();
                if (eof()) {
                    error = "Unterminated JSON array";
                    return false;
                }
                if (s_[pos_] == ']') {
                    ++pos_;
                    return true;
                }
                if (s_[pos_] != ',') {
                    error = "Expected ',' or ']' in JSON array";
                    return false;
                }
                ++pos_;
            }
        }

        bool parseObject(JsonValue& out, std::string& error) {
            ++pos_; // '{'
            out = JsonValue::object();
            skipWhitespace();
            if (!eof() && s_[pos_] == '}') {
                ++pos_;
                return true;
            }
            while (true) {
                skipWhitespace();
                std::string key;
                if (!parseString(key, error)) return false;
                skipWhitespace();
                if (eof() || s_[pos_] != ':') {
                    error = "Expected ':' after object key";
                    return false;
                }
                ++pos_;
                JsonValue val;
                if (!parseValue(val, error)) return false;
                out[key] = val;
                skipWhitespace();
                if (eof()) {
                    error = "Unterminated JSON object";
                    return false;
                }
                if (s_[pos_] == '}') {
                    ++pos_;
                    return true;
                }
                if (s_[pos_] != ',') {
                    error = "Expected ',' or '}' in JSON object";
                    return false;
                }
                ++pos_;
            }
        }
    };
};

} // namespace vridhamitra

#endif // VRIDHAMITRA_JSON_HPP
