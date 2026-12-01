#include "PrimitiveSerializer.h"

#include <charconv>
#include <cmath>
#include <iomanip>
#include <locale>
#include <map>
#include <optional>
#include <sstream>

namespace PrimitiveSerializer {

namespace {

const std::string kBom = "\xEF\xBB\xBF";

std::string trim(const std::string& s) {
    const char* ws = " \t\r\n";
    const auto first = s.find_first_not_of(ws);
    if (first == std::string::npos) return {};
    const auto last = s.find_last_not_of(ws);
    return s.substr(first, last - first + 1);
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (true) {
        const auto pos = s.find(sep, start);
        if (pos == std::string::npos) {
            parts.push_back(s.substr(start));
            break;
        }
        parts.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

std::vector<std::string> splitLines(const std::string& s) {
    std::vector<std::string> lines;
    std::string current;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '\r' || c == '\n') {
            if (c == '\r' && i + 1 < s.size() && s[i + 1] == '\n') ++i;
            lines.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    if (!current.empty()) lines.push_back(current);
    return lines;
}

std::string stripBom(const std::string& s) {
    if (s.compare(0, kBom.size(), kBom) == 0) return s.substr(kBom.size());
    return s;
}

bool tryParseFloat(const std::string& text, float& out) {
    const std::string t = trim(text);
    if (t.empty()) return false;
    if (t == "NaN") {
        out = std::nanf("");
        return true;
    }
    if (t == "Infinity" || t == "+Infinity") {
        out = HUGE_VALF;
        return true;
    }
    if (t == "-Infinity") {
        out = -HUGE_VALF;
        return true;
    }
    std::istringstream is(t);
    is.imbue(std::locale::classic());
    float v = 0.0f;
    is >> v;
    if (is.fail()) return false;
    char rest;
    if (is >> rest) return false;  // после числа остались посторонние символы
    out = v;
    return true;
}

void splitScientific(const std::string& sci, bool& negative, std::string& digits, int& exp10) {
    std::size_t i = 0;
    negative = false;
    if (sci[i] == '-') {
        negative = true;
        ++i;
    }
    const auto ePos = sci.find_first_of("eE", i);
    const std::string mantissa = sci.substr(i, ePos - i);
    exp10 = std::stoi(sci.substr(ePos + 1));
    digits.clear();
    for (char c : mantissa)
        if (c != '.') digits += c;
    while (digits.size() > 1 && digits.back() == '0') digits.pop_back();
}

}  // namespace

std::string formatFloat(float value) {
    if (std::isnan(value)) return "NaN";
    if (std::isinf(value)) return value > 0 ? "Infinity" : "-Infinity";
    if (value == 0.0f) return std::signbit(value) ? "-0" : "0";

    std::string sci;
    for (int precision = 1; precision <= 9; ++precision) {
        std::ostringstream os;
        os.imbue(std::locale::classic());
        os << std::scientific << std::setprecision(precision - 1) << value;
        sci = os.str();
        float back = 0.0f;
        if (tryParseFloat(sci, back) && back == value) break;
    }

    bool negative = false;
    std::string digits;
    int exp10 = 0;
    splitScientific(sci, negative, digits, exp10);

    const int n = static_cast<int>(digits.size());
    std::string out = negative ? "-" : "";

    if (exp10 < -4 || exp10 >= 15) {
        out += digits[0];
        if (n > 1) out += "." + digits.substr(1);
        const int absExp = exp10 < 0 ? -exp10 : exp10;
        out += exp10 < 0 ? "E-" : "E+";
        if (absExp < 10) out += "0";
        out += std::to_string(absExp);
    } else if (exp10 >= 0) {
        if (n <= exp10 + 1) {
            out += digits + std::string(exp10 + 1 - n, '0');
        } else {
            out += digits.substr(0, exp10 + 1) + "." + digits.substr(exp10 + 1);
        }
    } else {
        out += "0." + std::string(-exp10 - 1, '0') + digits;
    }
    return out;
}

float parseFloat(const std::string& text) {
    float v = 0.0f;
    if (!tryParseFloat(text, v)) throw SerializerError("Некорректное число: '" + text + "'");
    return v;
}

int parseInt(const std::string& text) {
    const std::string t = trim(text);
    const char* begin = t.data();
    const char* end = begin + t.size();
    if (begin != end && *begin == '+') ++begin;
    int v = 0;
    const auto [ptr, ec] = std::from_chars(begin, end, v);
    if (begin == end || ec != std::errc() || ptr != end)
        throw SerializerError("Некорректное целое число: '" + text + "'");
    return v;
}

namespace {

std::string vec3ToString(const Vec3& v) {
    return formatFloat(v.x) + ";" + formatFloat(v.y) + ";" + formatFloat(v.z);
}

std::string vec4ToString(const Vec4& v) {
    return formatFloat(v.x) + ";" + formatFloat(v.y) + ";" + formatFloat(v.z) + ";" + formatFloat(v.w);
}

Vec3 stringToVec3(const std::string& s) {
    const auto p = split(s, ';');
    if (p.size() < 3) throw SerializerError("Ожидалось 3 числа через ';': '" + s + "'");
    return Vec3{parseFloat(p[0]), parseFloat(p[1]), parseFloat(p[2])};
}

Vec4 stringToVec4(const std::string& s) {
    const auto p = split(s, ';');
    if (p.size() < 4) throw SerializerError("Ожидалось 4 числа через ';': '" + s + "'");
    return Vec4{parseFloat(p[0]), parseFloat(p[1]), parseFloat(p[2]), parseFloat(p[3])};
}

std::optional<float> nullableFloat(const std::string& s) {
    if (s.empty()) return std::nullopt;
    return parseFloat(s);
}

std::optional<int> nullableInt(const std::string& s) {
    if (s.empty()) return std::nullopt;
    return parseInt(s);
}

// Создание запроса по имени типа и "сырым" параметрам (пустая строка = параметр не задан).
// Возвращает nullptr для неизвестного типа.
RequestPtr makeRequest(const std::string& type, const std::string& p1, const std::string& p2,
                       const std::string& p3, const std::string& p4, const Vec3& coords,
                       const Vec3& rot, const Vec3& rotSpeed, const Vec4& color) {
    if (type == "CubeRequest")
        return std::make_shared<CubeRequest>(nullableFloat(p1), coords, rot, rotSpeed, color);
    if (type == "TorusRequest")
        return std::make_shared<TorusRequest>(nullableFloat(p1), nullableFloat(p2), nullableInt(p3),
                                              nullableInt(p4), coords, rot, rotSpeed, color);
    if (type == "CylinderRequest")
        return std::make_shared<CylinderRequest>(nullableFloat(p1), nullableFloat(p2), nullableInt(p3),
                                                 coords, rot, rotSpeed, color);
    if (type == "SphereRequest")
        return std::make_shared<SphereRequest>(nullableFloat(p1), nullableInt(p2), nullableInt(p3),
                                               coords, rot, rotSpeed, color);
    if (type == "Star2DRequest")
        return std::make_shared<Star2DRequest>(nullableFloat(p1), nullableFloat(p2), nullableFloat(p3),
                                               nullableInt(p4), coords, rot, rotSpeed, color);
    return nullptr;
}

}  // namespace

std::string toText(const Request& request) {
    std::string out;
    out += std::string("Type=") + request.typeName() + "\n";
    out += "Name=" + request.name + "\n";
    out += "Coordinates=" + vec3ToString(request.coordinates) + "\n";
    out += "Rotation=" + vec3ToString(request.rotation) + "\n";
    out += "RotationSpeed=" + vec3ToString(request.rotationSpeed) + "\n";
    out += "Color=" + vec4ToString(request.color) + "\n";

    switch (request.type()) {
        case RequestType::Cube: {
            const auto& c = static_cast<const CubeRequest&>(request);
            out += "Side=" + formatFloat(c.side) + "\n";
            break;
        }
        case RequestType::Torus: {
            const auto& t = static_cast<const TorusRequest&>(request);
            out += "R=" + formatFloat(t.R) + "\n";
            out += "r=" + formatFloat(t.r) + "\n";
            out += "Segments=" + std::to_string(t.segments) + "\n";
            out += "Sides=" + std::to_string(t.sides) + "\n";
            break;
        }
        case RequestType::Cylinder: {
            const auto& c = static_cast<const CylinderRequest&>(request);
            out += "R=" + formatFloat(c.R) + "\n";
            out += "H=" + formatFloat(c.H) + "\n";
            out += "Segments=" + std::to_string(c.segments) + "\n";
            break;
        }
        case RequestType::Sphere: {
            const auto& s = static_cast<const SphereRequest&>(request);
            out += "R=" + formatFloat(s.R) + "\n";
            out += "Slices=" + std::to_string(s.slices) + "\n";
            out += "Stacks=" + std::to_string(s.stacks) + "\n";
            break;
        }
        case RequestType::Star2D: {
            const auto& s = static_cast<const Star2DRequest&>(request);
            out += "OuterRadius=" + formatFloat(s.outerRadius) + "\n";
            out += "InnerRadius=" + formatFloat(s.innerRadius) + "\n";
            out += "Thickness=" + formatFloat(s.thickness) + "\n";
            out += "Points=" + std::to_string(s.points) + "\n";
            break;
        }
    }
    return out;
}

RequestPtr fromText(const std::string& content) {
    std::map<std::string, std::string> dict;
    for (const auto& line : splitLines(stripBom(content))) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        dict[line.substr(0, eq)] = line.substr(eq + 1);
    }

    auto required = [&](const char* key) -> const std::string& {
        const auto it = dict.find(key);
        if (it == dict.end()) throw SerializerError(std::string("Отсутствует обязательное поле '") + key + "'");
        return it->second;
    };
    auto opt = [&](const char* key) -> std::string {
        const auto it = dict.find(key);
        return it == dict.end() ? std::string() : it->second;
    };

    const std::string type = required("Type");
    const Vec3 coords = stringToVec3(required("Coordinates"));
    const Vec3 rot = stringToVec3(required("Rotation"));
    const Vec3 rotSpeed = stringToVec3(required("RotationSpeed"));
    const Vec4 color = stringToVec4(required("Color"));

    RequestPtr result;
    if (type == "CubeRequest") {
        result = makeRequest(type, opt("Side"), "", "", "", coords, rot, rotSpeed, color);
    } else if (type == "TorusRequest") {
        result = makeRequest(type, opt("R"), opt("r"), opt("Segments"), opt("Sides"),
                             coords, rot, rotSpeed, color);
    } else if (type == "CylinderRequest") {
        result = makeRequest(type, opt("R"), opt("H"), opt("Segments"), "", coords, rot,
                             rotSpeed, color);
    } else if (type == "SphereRequest") {
        result = makeRequest(type, opt("R"), opt("Slices"), opt("Stacks"), "", coords, rot,
                             rotSpeed, color);
    } else if (type == "Star2DRequest") {
        result = makeRequest(type, opt("OuterRadius"), opt("InnerRadius"), opt("Thickness"),
                             opt("Points"), coords, rot, rotSpeed, color);
    }
    if (!result) throw SerializerError("Неизвестный тип примитива: " + type);
    return result;
}

std::string toCsv(const std::vector<RequestPtr>& requests) {
    std::string out = kBom;
    out += "Type;Name;PosX;PosY;PosZ;RotX;RotY;RotZ;"
        "RotSpeedX;RotSpeedY;RotSpeedZ;"
        "ColorR;ColorG;ColorB;ColorA;"
        "Param1;Param2;Param3;Param4;,Param5\n";

    for (const auto& request : requests) {
        std::string p1, p2, p3, p4, p5;

        switch (request->type()) {
            case RequestType::Cube: {
                const auto& c = static_cast<const CubeRequest&>(*request);
                p1 = formatFloat(c.side);
                break;
            }
            case RequestType::Torus: {
                const auto& t = static_cast<const TorusRequest&>(*request);
                p1 = formatFloat(t.R);
                p2 = formatFloat(t.r);
                p3 = std::to_string(t.segments);
                p4 = std::to_string(t.sides);
                break;
            }
            case RequestType::Cylinder: {
                const auto& c = static_cast<const CylinderRequest&>(*request);
                p1 = formatFloat(c.R);
                p2 = formatFloat(c.H);
                p3 = std::to_string(c.segments);
                break;
            }
            case RequestType::Sphere: {
                const auto& s = static_cast<const SphereRequest&>(*request);
                p1 = formatFloat(s.R);
                p2 = std::to_string(s.slices);
                p3 = std::to_string(s.stacks);
                break;
            }
            case RequestType::Star2D: {
                const auto& s = static_cast<const Star2DRequest&>(*request);
                p1 = formatFloat(s.outerRadius);
                p2 = formatFloat(s.innerRadius);
                p3 = formatFloat(s.thickness);
                p4 = std::to_string(s.points);
                break;
            }
        }

        out += std::string(request->typeName()) + ";";
        out += "\"" + request->name + "\";";
        out += formatFloat(request->coordinates.x) + ";" + formatFloat(request->coordinates.y) + ";" +
               formatFloat(request->coordinates.z) + ";";
        out += formatFloat(request->rotation.x) + ";" + formatFloat(request->rotation.y) + ";" +
               formatFloat(request->rotation.z) + ";";
        out += formatFloat(request->rotationSpeed.x) + ";" + formatFloat(request->rotationSpeed.y) + ";" +
               formatFloat(request->rotationSpeed.z) + ";";
        out += formatFloat(request->color.x) + ";" + formatFloat(request->color.y) + ";" +
               formatFloat(request->color.z) + ";" + formatFloat(request->color.w) + ";";
        out += p1 + ";" + p2 + ";" + p3 + ";" + p4 + ";" + p5 + "\n";
    }
    return out;
}

std::vector<RequestPtr> fromCsv(const std::string& content) {
    std::vector<RequestPtr> requests;
    const auto lines = splitLines(stripBom(content));
    if (lines.size() < 2) return requests;

    for (std::size_t i = 1; i < lines.size(); ++i) {
        const auto parts = split(lines[i], ';');
        if (parts.size() < 16) continue;

        try {
            const std::string& type = parts[0];
            const Vec3 coords{parseFloat(parts[2]), parseFloat(parts[3]), parseFloat(parts[4])};
            const Vec3 rot{parseFloat(parts[5]), parseFloat(parts[6]), parseFloat(parts[7])};
            const Vec3 rotSpeed{parseFloat(parts[8]), parseFloat(parts[9]), parseFloat(parts[10])};
            const Vec4 color{parseFloat(parts[11]), parseFloat(parts[12]), parseFloat(parts[13]),
                             parseFloat(parts[14])};

            const std::string p1 = parts.size() > 15 ? parts[15] : "";
            const std::string p2 = parts.size() > 16 ? parts[16] : "";
            const std::string p3 = parts.size() > 17 ? parts[17] : "";
            const std::string p4 = parts.size() > 18 ? parts[18] : "";

            if (auto request = makeRequest(type, p1, p2, p3, p4, coords, rot, rotSpeed, color))
                requests.push_back(std::move(request));
        } catch (const SerializerError& e) {
            throw SerializerError("Строка " + std::to_string(i + 1) + ": " + e.what());
        }
    }
    return requests;
}

}  // namespace PrimitiveSerializer
