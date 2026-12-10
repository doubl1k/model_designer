#include "Config.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace config {

namespace {

constexpr double kMaxGridLines = 200.0;

Issue makeIssue(Issue::Severity sev, Source src, const std::string& where, const std::string& key, Message m) {
    Issue i;
    i.severity = sev;
    i.source = src;
    i.where = where;
    i.key = key;
    i.message = std::move(m);
    return i;
}

std::string numText(double d) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.10g", d);
    return buf;
}

std::vector<std::string> splitChoices(const char* choices) {
    std::vector<std::string> out;
    std::string cur;
    for (const char* p = choices ? choices : ""; *p; ++p) {
        if (*p == '|') {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += *p;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

bool isLanguageCode(const std::string& s) {
    if (s == "auto") return true;

    const std::size_t us = s.find('_');
    const std::string lang = s.substr(0, us);
    if (lang.size() < 2 || lang.size() > 3) return false;
    for (char c : lang)
        if (c < 'a' || c > 'z') return false;
    if (us == std::string::npos) return true;
    const std::string region = s.substr(us + 1);
    if (region.size() != 2) return false;
    return std::isupper(static_cast<unsigned char>(region[0])) && std::isupper(static_cast<unsigned char>(region[1]));
}

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

#define GET_NUM(f) [](const AppConfig& c) -> ParamValue { return static_cast<double>(c.f); }
#define SET_DBL(f) [](AppConfig& c, const ParamValue& v) { c.f = std::get<double>(v); }
#define SET_INT(f) [](AppConfig& c, const ParamValue& v) { c.f = static_cast<int>(std::get<double>(v)); }
#define GET_STR(f) [](const AppConfig& c) -> ParamValue { return c.f; }
#define SET_STR(f) [](AppConfig& c, const ParamValue& v) { c.f = std::get<std::string>(v); }
#define GET_LST(f) [](const AppConfig& c) -> ParamValue { return c.f; }
#define SET_LST(f) [](AppConfig& c, const ParamValue& v) { c.f = std::get<std::vector<std::string>>(v); }

const std::vector<ParamDesc>& table() {
    static const std::vector<ParamDesc> t = {

        {"language", ParamKind::Language, 0, 0, nullptr, true, "language", nullptr, false,
         GET_STR(language), SET_STR(language)},
        {"camera.fovYDeg", ParamKind::Number, 10, 120, nullptr, true, "fov", "fov", false,
         GET_NUM(camera.fovYDeg), SET_DBL(camera.fovYDeg)},
        {"camera.nearPlane", ParamKind::Number, 0.001, 10, nullptr, true, nullptr, nullptr, false,
         GET_NUM(camera.nearPlane), SET_DBL(camera.nearPlane)},
        {"camera.farPlane", ParamKind::Number, 10, 100000, nullptr, true, nullptr, nullptr, false,
         GET_NUM(camera.farPlane), SET_DBL(camera.farPlane)},
        {"camera.minDistance", ParamKind::Number, 0.01, 100, nullptr, true, nullptr, nullptr, false,
         GET_NUM(camera.minDistance), SET_DBL(camera.minDistance)},
        {"camera.maxDistance", ParamKind::Number, 1, 100000, nullptr, true, nullptr, nullptr, false,
         GET_NUM(camera.maxDistance), SET_DBL(camera.maxDistance)},
        {"camera.orbitDegPerPixel", ParamKind::Number, 0.01, 5, nullptr, true, "orbit-sensitivity", nullptr, false, GET_NUM(camera.orbitDegPerPixel), SET_DBL(camera.orbitDegPerPixel)},
        {"camera.zoomFactor", ParamKind::Number, 0.5, 0.99, nullptr, true, nullptr, nullptr, false,
         GET_NUM(camera.zoomFactor), SET_DBL(camera.zoomFactor)},
        {"grid.halfSize", ParamKind::Number, 1, 10000, nullptr, true, "grid-half-size", nullptr,
         false, GET_NUM(grid.halfSize), SET_DBL(grid.halfSize)},
        {"grid.step", ParamKind::Number, 0.1, 1000, nullptr, true, "grid-step", "gridStep", false,
         GET_NUM(grid.step), SET_DBL(grid.step)},
        {"animation.fps", ParamKind::Integer, 1, 240, nullptr, true, "fps", "fps", false,
         GET_NUM(animation.fps), SET_INT(animation.fps)},
        {"logging.level", ParamKind::Enum, 0, 0, "debug|info|warning|error", true, "log-level",
         "logLevel", false, GET_STR(logging.level), SET_STR(logging.level)},
        {"graphics.msaaSamples", ParamKind::Integer, 0, 8, nullptr, false, "msaa", nullptr, false,
         GET_NUM(graphics.msaaSamples), SET_INT(graphics.msaaSamples)},
        {"updates.autoCheck", ParamKind::Enum, 0, 0, "on|off", true, "auto-update-check", nullptr, false,
         GET_STR(updates.autoCheck), SET_STR(updates.autoCheck)},
        {"paths.lastOpenDir", ParamKind::Text, 0, 0, nullptr, true, nullptr, "lastOpenDir", true,
         GET_STR(paths.lastOpenDir), SET_STR(paths.lastOpenDir)},
        {"recentFiles", ParamKind::List, 0, 0, nullptr, true, nullptr, "recent", true, GET_LST(recentFiles),
         SET_LST(recentFiles)},
    };
    return t;
}

struct Invariant {
    const char* messageKey;
    std::vector<const char*> keys;
    bool (*ok)(const AppConfig&);
};

const std::vector<Invariant>& invariants() {
    static const std::vector<Invariant> t = {
        {"config.invariant.distances", {"camera.minDistance", "camera.maxDistance"},
         [](const AppConfig& c) { return c.camera.minDistance < c.camera.maxDistance; }},
        {"config.invariant.planes", {"camera.nearPlane", "camera.farPlane"},
         [](const AppConfig& c) { return c.camera.nearPlane < c.camera.farPlane; }},
        {"config.invariant.gridStep", {"grid.step", "grid.halfSize"},
         [](const AppConfig& c) { return c.grid.step <= c.grid.halfSize; }},
        {"config.invariant.gridDense", {"grid.step", "grid.halfSize"},
         [](const AppConfig& c) { return c.grid.halfSize / c.grid.step <= kMaxGridLines; }},
    };
    return t;
}

ParamValue fromJson(const ParamDesc& d, const json::Value& v, std::vector<Issue>* warnings, Source src,
                    const std::string& where) {
    const std::string key = d.key;
    switch (d.kind) {
        case ParamKind::Number:
            if (!v.isNumber()) throw ConfigError(Message("config.expectedNumber").arg(key));
            return v.asNumber();
        case ParamKind::Integer: {
            if (!v.isNumber()) throw ConfigError(Message("config.expectedInteger").arg(key));
            const double n = v.asNumber();
            if (std::floor(n) != n) throw ConfigError(Message("config.expectedInteger").arg(key));
            return n;
        }
        case ParamKind::Enum:
        case ParamKind::Text:
        case ParamKind::Language:
            if (!v.isString()) throw ConfigError(Message("config.expectedString").arg(key));
            return v.asString();
        case ParamKind::List: {
            if (!v.isArray()) throw ConfigError(Message("config.expectedList").arg(key));
            std::vector<std::string> items;
            for (std::size_t i = 0; i < v.size(); ++i) {
                if (!v.at(i).isString()) throw ConfigError(Message("config.badListItem").arg(key));
                items.push_back(v.at(i).asString());
            }
            if (items.size() > kMaxRecentFiles) {
                items.resize(kMaxRecentFiles);
                if (warnings)
                    warnings->push_back(makeIssue(Issue::Severity::Warning, src, where, key,
                                                  Message("config.listTruncated").arg(key).arg(
                                                      static_cast<long long>(kMaxRecentFiles))));
            }
            return items;
        }
    }
    throw ConfigError(Message("config.expectedString").arg(key));
}

ParamValue fromText(const ParamDesc& d, const std::string& raw) {
    const std::string key = d.key;
    const std::string text = trim(raw);
    switch (d.kind) {
        case ParamKind::Number:
        case ParamKind::Integer: {
            const char* msg = d.kind == ParamKind::Number ? "config.expectedNumber" : "config.expectedInteger";
            if (text.empty()) throw ConfigError(Message(msg).arg(key));
            char* end = nullptr;
            const double n = std::strtod(text.c_str(), &end);
            if (*end != '\0' || !std::isfinite(n)) throw ConfigError(Message(msg).arg(key));
            if (d.kind == ParamKind::Integer && std::floor(n) != n) throw ConfigError(Message(msg).arg(key));
            return n;
        }
        case ParamKind::Enum: {
            std::string low = text;
            std::transform(low.begin(), low.end(), low.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return low;
        }
        case ParamKind::Text:
        case ParamKind::Language:
            return text;
        case ParamKind::List:
            throw ConfigError(Message("config.notSettableFromText").arg(key));
    }
    throw ConfigError(Message("config.notSettableFromText").arg(key));
}

bool isGroupPrefix(const std::string& prefix) {
    const std::string p = prefix + ".";
    for (const ParamDesc& d : table())
        if (std::string(d.key).compare(0, p.size(), p) == 0) return true;
    return false;
}

void walk(const json::Value& obj, const std::string& prefix, Source src, const std::string& where, Layer& out) {
    for (std::size_t i = 0; i < obj.size(); ++i) {
        const std::string& name = obj.keyAt(i);
        const json::Value& v = obj.valueAt(i);
        if (!name.empty() && name[0] == '_') continue;
        if (prefix.empty() && name == "schemaVersion") continue;
        const std::string full = prefix.empty() ? name : prefix + "." + name;
        if (const ParamDesc* d = findParam(full)) {
            try {
                ParamValue pv = fromJson(*d, v, &out.issues, src, where);
                validateValue(*d, pv);
                out.values[full] = Entry{std::move(pv), where};
            } catch (const ConfigError& e) {
                out.issues.push_back(makeIssue(Issue::Severity::Error, src, where, full, e.message()));
            }
        } else if (v.isObject() && isGroupPrefix(full)) {
            walk(v, full, src, where, out);
        } else {
            out.issues.push_back(makeIssue(Issue::Severity::Warning, src, where, full,
                                           Message("config.unknownKey").arg(full)));
        }
    }
}

}

const char* sourceName(Source s) {
    switch (s) {
        case Source::Default: return "default";
        case Source::App: return "app file";
        case Source::Profile: return "profile";
        case Source::User: return "user file";
        case Source::Cli: return "command line";
    }
    return "?";
}

bool operator==(const AppConfig& a, const AppConfig& b) {
    for (const ParamDesc& d : table())
        if (getValue(a, d) != getValue(b, d)) return false;
    return true;
}

const std::vector<ParamDesc>& params() { return table(); }

const ParamDesc* findParam(const std::string& key) {
    for (const ParamDesc& d : table())
        if (key == d.key) return &d;
    return nullptr;
}

AppConfig defaultConfig() { return AppConfig(); }

ParamValue getValue(const AppConfig& cfg, const ParamDesc& d) { return d.get(cfg); }

std::string toText(const ParamValue& v) {
    if (const double* n = std::get_if<double>(&v)) return numText(*n);
    if (const std::string* s = std::get_if<std::string>(&v)) return "\"" + *s + "\"";
    std::string out = "[";
    const auto& list = std::get<std::vector<std::string>>(v);
    for (std::size_t i = 0; i < list.size(); ++i) out += (i ? ", \"" : "\"") + list[i] + "\"";
    return out + "]";
}

bool hasErrors(const std::vector<Issue>& issues) {
    return std::any_of(issues.begin(), issues.end(), [](const Issue& i) { return i.severity == Issue::Severity::Error; });
}

void validateValue(const ParamDesc& d, const ParamValue& v) {
    const std::string key = d.key;
    switch (d.kind) {
        case ParamKind::Number:
        case ParamKind::Integer: {
            const double* n = std::get_if<double>(&v);
            if (!n || !std::isfinite(*n))
                throw ConfigError(Message(d.kind == ParamKind::Number ? "config.expectedNumber" : "config.expectedInteger").arg(key));
            if (d.kind == ParamKind::Integer && std::floor(*n) != *n)
                throw ConfigError(Message("config.expectedInteger").arg(key));
            if (*n < d.min || *n > d.max)
                throw ConfigError(
                    Message("config.outOfRange").arg(key).arg(numText(*n)).arg(numText(d.min)).arg(numText(d.max)));
            return;
        }
        case ParamKind::Enum: {
            const std::string* s = std::get_if<std::string>(&v);
            if (!s) throw ConfigError(Message("config.expectedString").arg(key));
            const auto options = splitChoices(d.choices);
            if (std::find(options.begin(), options.end(), *s) == options.end())
                throw ConfigError(Message("config.badChoice").arg(key).arg(*s).arg(std::string(d.choices)));
            return;
        }
        case ParamKind::Language: {
            const std::string* s = std::get_if<std::string>(&v);
            if (!s) throw ConfigError(Message("config.expectedString").arg(key));
            if (!isLanguageCode(*s)) throw ConfigError(Message("config.badLanguage").arg(key).arg(*s));
            return;
        }
        case ParamKind::Text:
            if (!std::get_if<std::string>(&v)) throw ConfigError(Message("config.expectedString").arg(key));
            return;
        case ParamKind::List: {
            const auto* l = std::get_if<std::vector<std::string>>(&v);
            if (!l) throw ConfigError(Message("config.expectedList").arg(key));
            if (l->size() > kMaxRecentFiles)
                throw ConfigError(Message("config.listTruncated").arg(key).arg(static_cast<long long>(kMaxRecentFiles)));
            return;
        }
    }
}

int detectSchemaVersion(const json::Value& root) {
    if (!root.isObject()) return kSchemaVersion;
    const json::Value* v = root.find("schemaVersion");
    if (!v) return 0;
    if (!v->isNumber()) throw ConfigError(Message("config.badSchemaVersion"));
    const double n = v->asNumber();
    if (std::floor(n) != n || n < 0 || n > 1e6) throw ConfigError(Message("config.badSchemaVersion"));
    return static_cast<int>(n);
}

json::Value migrate(const json::Value& root, int fromVersion) {
    if (fromVersion >= kSchemaVersion || !root.isObject()) return root;

    std::vector<std::pair<std::string, json::Value>> flat;
    for (std::size_t i = 0; i < root.size(); ++i) {
        const std::string& k = root.keyAt(i);
        std::string target = k;
        for (const ParamDesc& d : table())
            if (d.legacyKey && k == d.legacyKey) target = d.key;
        flat.emplace_back(target, root.valueAt(i));
    }

    json::Value out = json::Value::object();
    out.set("schemaVersion", json::Value::number(static_cast<double>(kSchemaVersion)));
    std::set<std::string> doneGroups;
    for (const auto& item : flat) {
        const std::size_t dot = item.first.find('.');
        if (dot == std::string::npos) {
            if (item.first != "schemaVersion") out.set(item.first, item.second);
            continue;
        }
        const std::string group = item.first.substr(0, dot);
        if (!doneGroups.insert(group).second) continue;
        json::Value g = json::Value::object();
        for (const auto& other : flat)
            if (other.first.compare(0, group.size() + 1, group + ".") == 0)
                g.set(other.first.substr(group.size() + 1), other.second);
        out.set(group, g);
    }
    return out;
}

Layer parseLayer(const json::Value& root, Source src, const std::string& where) {
    if (!root.isObject()) throw ConfigError(Message("config.rootNotObject"));
    const int version = detectSchemaVersion(root);
    if (version > kSchemaVersion) throw ConfigError(Message("config.newerVersion").arg(static_cast<long long>(version)));

    Layer layer;
    layer.fromVersion = version;
    layer.migrated = version < kSchemaVersion;
    walk(layer.migrated ? migrate(root, version) : root, std::string(), src, where, layer);
    return layer;
}

Layer parseTextLayer(const std::vector<TextEntry>& entries, Source src) {
    Layer layer;
    for (const TextEntry& e : entries) {
        const ParamDesc* d = findParam(e.key);
        if (!d) {
            layer.issues.push_back(makeIssue(Issue::Severity::Error, src, e.where, e.key,
                                             Message("config.unknownKey").arg(e.key)));
            continue;
        }
        try {
            ParamValue v = fromText(*d, e.text);
            validateValue(*d, v);
            layer.values[e.key] = Entry{std::move(v), e.where};
        } catch (const ConfigError& ex) {
            layer.issues.push_back(makeIssue(Issue::Severity::Error, src, e.where, e.key, ex.message()));
        }
    }
    return layer;
}

Resolved::Resolved() : value(defaultConfig()) {
    for (const ParamDesc& d : table()) origins[d.key] = Origin{Source::Default, "built into the program"};
}

std::vector<Issue> applyLayer(Resolved& target, const Layer& layer, Source src) {
    std::vector<Issue> issues = layer.issues;
    Resolved next = target;
    std::set<std::string> applied;

    for (const auto& kv : layer.values) {
        const ParamDesc* d = findParam(kv.first);
        if (!d) continue;
        d->set(next.value, kv.second.value);
        next.origins[kv.first] = Origin{src, kv.second.where};
        applied.insert(kv.first);
    }

    for (int pass = 0; pass < 4; ++pass) {
        bool violated = false;
        for (const Invariant& inv : invariants()) {
            if (inv.ok(next.value)) continue;
            bool reverted = false;
            std::string where;
            for (const char* k : inv.keys) {
                if (!applied.count(k)) continue;
                const ParamDesc* d = findParam(k);
                d->set(next.value, getValue(target.value, *d));
                next.origins[k] = target.origins[k];
                applied.erase(k);
                reverted = true;
                where = layer.values.at(k).where;
            }
            if (reverted) {
                violated = true;
                issues.push_back(makeIssue(Issue::Severity::Error, src, where, inv.keys.front(), Message(inv.messageKey)));
            }
        }
        if (!violated) break;
    }
    target = std::move(next);
    return issues;
}

std::vector<Issue> mergeInto(Resolved& target, const json::Value& layerJson, Source src, const std::string& where) {
    try {
        return applyLayer(target, parseLayer(layerJson, src, where), src);
    } catch (const ConfigError& e) {
        return {makeIssue(Issue::Severity::Error, src, where, std::string(), e.message())};
    }
}

json::Value toUserJson(const std::map<std::string, Entry>& user, const AppConfig& base) {
    json::Value root = json::Value::object();
    root.set("schemaVersion", json::Value::number(static_cast<double>(kSchemaVersion)));

    std::vector<std::pair<std::string, json::Value>> items;
    for (const ParamDesc& d : table()) {
        const auto it = user.find(d.key);
        if (it == user.end()) continue;
        if (it->second.value == getValue(base, d)) continue;
        json::Value v;
        if (const double* n = std::get_if<double>(&it->second.value)) {
            v = json::Value::number(*n);
        } else if (const std::string* s = std::get_if<std::string>(&it->second.value)) {
            v = json::Value::string(*s);
        } else {
            v = json::Value::array();
            for (const std::string& item : std::get<std::vector<std::string>>(it->second.value))
                v.push(json::Value::string(item));
        }
        items.emplace_back(d.key, std::move(v));
    }

    std::set<std::string> doneGroups;
    for (const auto& item : items) {
        const std::size_t dot = item.first.find('.');
        if (dot == std::string::npos) {
            root.set(item.first, item.second);
            continue;
        }
        const std::string group = item.first.substr(0, dot);
        if (!doneGroups.insert(group).second) continue;
        json::Value g = json::Value::object();
        for (const auto& other : items)
            if (other.first.compare(0, group.size() + 1, group + ".") == 0)
                g.set(other.first.substr(group.size() + 1), other.second);
        root.set(group, g);
    }
    return root;
}

std::string serializeUserLayer(const std::map<std::string, Entry>& user, const AppConfig& base) {
    return json::stringify(toUserJson(user, base), true);
}

std::string formatReport(const Resolved& r, const std::string& profile, const std::vector<SourceInfo>& sources) {
    std::string out = "3D Constructor - effective configuration\n";
    out += "profile: " + profile + "\n\nsources (lowest priority first):\n";
    int n = 1;
    for (const SourceInfo& s : sources) {
        char line[1024];
        std::snprintf(line, sizeof line, "  %d. %-13s %s  [%s]\n", n++, sourceName(s.source), s.description.c_str(),
                      s.state.c_str());
        out += line;
    }
    out += "\nvalues:\n";
    for (const ParamDesc& d : table()) {
        const Origin& o = r.origins.at(d.key);
        const std::string value = toText(getValue(r.value, d));
        std::string origin = sourceName(o.source);
        if (o.source != Source::Default && !o.where.empty()) origin += ": " + o.where;
        char line[2048];
        std::snprintf(line, sizeof line, "  %-26s = %-14s [%s]%s\n", d.key, value.c_str(), origin.c_str(),
                      d.hot ? "" : "  (restart required)");
        out += line;
    }
    return out;
}

bool isKnownProfile(const std::string& name) {
    return name == "development" || name == "testing" || name == "production";
}

ProfileChoice chooseProfile(const std::optional<std::string>& cli) {
    ProfileChoice c;
    c.name = "production";
    if (!cli || trim(*cli).empty()) return c;
    const std::string name = trim(*cli);
    if (isKnownProfile(name)) {
        c.name = name;
    } else {
        c.issue = makeIssue(Issue::Severity::Warning, Source::Cli, "--profile", "profile",
                            Message("config.unknownProfile").arg(name));
    }
    return c;
}

}
