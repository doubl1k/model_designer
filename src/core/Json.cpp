#include "Json.h"

#include <charconv>
#include <cmath>
#include <cstdlib>

#include "PrimitiveSerializer.h"

namespace json {

Value Value::boolean(bool b) {
    Value v;
    v.type_ = Type::Bool;
    v.bool_ = b;
    return v;
}
Value Value::number(double d) {
    Value v;
    v.type_ = Type::Number;
    v.number_ = d;
    return v;
}
Value Value::number(float f) {
    return number(std::strtod(PrimitiveSerializer::formatFloat(f).c_str(), nullptr));
}
Value Value::string(std::string s) {
    Value v;
    v.type_ = Type::String;
    v.string_ = std::move(s);
    return v;
}
Value Value::array() {
    Value v;
    v.type_ = Type::Array;
    return v;
}
Value Value::object() {
    Value v;
    v.type_ = Type::Object;
    return v;
}

bool Value::asBool() const {
    if (type_ != Type::Bool) throw JsonError(Message("json.expectedBool"));
    return bool_;
}
double Value::asNumber() const {
    if (type_ != Type::Number) throw JsonError(Message("json.expectedNumber"));
    return number_;
}
const std::string& Value::asString() const {
    if (type_ != Type::String) throw JsonError(Message("json.expectedString"));
    return string_;
}

void Value::push(Value v) {
    if (type_ != Type::Array) throw JsonError(Message("json.notArray"));
    items_.push_back(std::move(v));
}
std::size_t Value::size() const { return items_.size(); }
const Value& Value::at(std::size_t i) const {
    if (i >= items_.size()) throw JsonError(Message("json.indexOutOfRange"));
    return items_[i];
}

void Value::set(const std::string& key, Value v) {
    if (type_ != Type::Object) throw JsonError(Message("json.notObject"));
    for (std::size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i] == key) {
            items_[i] = std::move(v);
            return;
        }
    }
    keys_.push_back(key);
    items_.push_back(std::move(v));
}
const Value* Value::find(const std::string& key) const {
    if (type_ != Type::Object) return nullptr;
    for (std::size_t i = 0; i < keys_.size(); ++i)
        if (keys_[i] == key) return &items_[i];
    return nullptr;
}

namespace {

class Parser {
public:
    explicit Parser(const std::string& text) : s_(text) {}

    Value parseDocument() {
        if (s_.compare(0, 3, "\xEF\xBB\xBF") == 0) pos_ = 3;
        Value v = parseValue(0);
        skipWs();
        if (pos_ != s_.size()) fail(Message("json.trailingChars"));
        return v;
    }

private:
    [[noreturn]] void fail(Message what) const {
        throw JsonError(Message("json.parseError").arg(static_cast<long long>(pos_)).arg(std::move(what)));
    }

    void skipWs() {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\n' || s_[pos_] == '\r'))
            ++pos_;
    }

    char peek() const { return pos_ < s_.size() ? s_[pos_] : '\0'; }

    bool consume(char c) {
        if (peek() == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    void expect(char c) {
        if (!consume(c)) fail(Message("json.expectedChar").arg(std::string(1, c)));
    }

    bool matchWord(const char* word) {
        const std::size_t n = std::char_traits<char>::length(word);
        if (s_.compare(pos_, n, word) == 0) {
            pos_ += n;
            return true;
        }
        return false;
    }

    Value parseValue(int depth) {
        if (depth > 64) fail(Message("json.tooDeep"));
        skipWs();
        const char c = peek();
        if (c == '{') return parseObject(depth);
        if (c == '[') return parseArray(depth);
        if (c == '"') return Value::string(parseString());
        if (c == 't' && matchWord("true")) return Value::boolean(true);
        if (c == 'f' && matchWord("false")) return Value::boolean(false);
        if (c == 'n' && matchWord("null")) return Value();
        if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
        fail(Message("json.unexpectedChar"));
    }

    Value parseObject(int depth) {
        expect('{');
        Value obj = Value::object();
        skipWs();
        if (consume('}')) return obj;
        while (true) {
            skipWs();
            if (peek() != '"') fail(Message("json.expectedKey"));
            std::string key = parseString();
            skipWs();
            expect(':');
            obj.set(key, parseValue(depth + 1));
            skipWs();
            if (consume(',')) continue;
            expect('}');
            return obj;
        }
    }

    Value parseArray(int depth) {
        expect('[');
        Value arr = Value::array();
        skipWs();
        if (consume(']')) return arr;
        while (true) {
            arr.push(parseValue(depth + 1));
            skipWs();
            if (consume(',')) continue;
            expect(']');
            return arr;
        }
    }

    Value parseNumber() {
        const std::size_t start = pos_;
        if (peek() == '-') ++pos_;
        while (pos_ < s_.size() &&
               ((s_[pos_] >= '0' && s_[pos_] <= '9') || s_[pos_] == '.' || s_[pos_] == 'e' || s_[pos_] == 'E' ||
                s_[pos_] == '+' || s_[pos_] == '-'))
            ++pos_;
        double value = 0.0;
        const auto result = std::from_chars(s_.data() + start, s_.data() + pos_, value);
        if (result.ec != std::errc() || result.ptr != s_.data() + pos_) {
            pos_ = start;
            fail(Message("json.badNumber"));
        }
        return Value::number(value);
    }

    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    unsigned parseHex4() {
        if (pos_ + 4 > s_.size()) fail(Message("json.truncatedEscape"));
        unsigned v = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = s_[pos_++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
            else fail(Message("json.badHexDigit"));
        }
        return v;
    }

    std::string parseString() {
        expect('"');
        std::string out;
        while (true) {
            if (pos_ >= s_.size()) fail(Message("json.unclosedString"));
            const char c = s_[pos_++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) fail(Message("json.controlChar"));
            if (c != '\\') {
                out += c;
                continue;
            }
            if (pos_ >= s_.size()) fail(Message("json.truncatedEscape"));
            const char e = s_[pos_++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    unsigned cp = parseHex4();
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        if (s_.compare(pos_, 2, "\\u") != 0) fail(Message("json.expectedLowSurrogate"));
                        pos_ += 2;
                        const unsigned low = parseHex4();
                        if (low < 0xDC00 || low > 0xDFFF) fail(Message("json.badSurrogate"));
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    }
                    appendUtf8(out, cp);
                    break;
                }
                default: fail(Message("json.unknownEscape"));
            }
        }
    }

    const std::string& s_;
    std::size_t pos_ = 0;
};

void writeString(std::string& out, const std::string& s) {
    out += '"';
    for (const char ch : s) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    static const char* hex = "0123456789abcdef";
                    out += "\\u00";
                    out += hex[c >> 4];
                    out += hex[c & 15];
                } else {
                    out += ch;
                }
        }
    }
    out += '"';
}

std::string numberToString(double d) {
    if (!std::isfinite(d)) return "0";
    char buf[64];
    const auto result = std::to_chars(buf, buf + sizeof buf, d);
    return std::string(buf, result.ptr);
}

bool isSimpleArray(const Value& v) {
    for (std::size_t i = 0; i < v.size(); ++i) {
        const Value& item = v.at(i);
        if (item.isArray() || item.isObject()) return false;
    }
    return true;
}

void write(std::string& out, const Value& v, bool pretty, int indent) {
    const auto newline = [&](int level) {
        if (!pretty) return;
        out += '\n';
        out.append(static_cast<std::size_t>(level) * 2, ' ');
    };
    switch (v.type()) {
        case Value::Type::Null: out += "null"; break;
        case Value::Type::Bool: out += v.asBool() ? "true" : "false"; break;
        case Value::Type::Number: out += numberToString(v.asNumber()); break;
        case Value::Type::String: writeString(out, v.asString()); break;
        case Value::Type::Array: {
            if (v.size() == 0) {
                out += "[]";
                break;
            }
            const bool inlineItems = pretty && isSimpleArray(v);
            out += '[';
            for (std::size_t i = 0; i < v.size(); ++i) {
                if (i) out += inlineItems ? ", " : ",";
                if (!inlineItems) newline(indent + 1);
                write(out, v.at(i), pretty, indent + 1);
            }
            if (!inlineItems) newline(indent);
            out += ']';
            break;
        }
        case Value::Type::Object: {
            if (v.size() == 0) {
                out += "{}";
                break;
            }
            out += '{';
            for (std::size_t i = 0; i < v.size(); ++i) {
                if (i) out += ',';
                newline(indent + 1);
                writeString(out, v.keyAt(i));
                out += pretty ? ": " : ":";
                write(out, v.valueAt(i), pretty, indent + 1);
            }
            newline(indent);
            out += '}';
            break;
        }
    }
}

}  // namespace

Value parse(const std::string& text) { return Parser(text).parseDocument(); }

std::string stringify(const Value& value, bool pretty) {
    std::string out;
    write(out, value, pretty, 0);
    if (pretty) out += '\n';
    return out;
}

}  // namespace json
