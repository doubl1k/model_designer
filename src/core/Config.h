#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "Json.h"
#include "Message.h"

namespace config {

constexpr int kSchemaVersion = 1;
constexpr std::size_t kMaxRecentFiles = 10;

enum class Source { Default = 0, App, Profile, User, Cli };

const char* sourceName(Source s);

struct CameraConfig {
    double fovYDeg = 45.0;
    double nearPlane = 0.1;
    double farPlane = 3000.0;
    double minDistance = 0.5;
    double maxDistance = 1500.0;
    double orbitDegPerPixel = 0.3;
    double zoomFactor = 0.9;
};

struct GridConfig {
    double halfSize = 100.0;
    double step = 10.0;
};

struct AnimationConfig {
    int fps = 60;
};

struct LoggingConfig {
    std::string level = "info";
};

struct GraphicsConfig {
    int msaaSamples = 4;
};

struct UpdatesConfig {
    std::string autoCheck = "on";
};

struct PathsConfig {
    std::string lastOpenDir;
};

struct AppConfig {
    std::string language = "auto";
    CameraConfig camera;
    GridConfig grid;
    AnimationConfig animation;
    LoggingConfig logging;
    GraphicsConfig graphics;
    UpdatesConfig updates;
    PathsConfig paths;
    std::vector<std::string> recentFiles;
};

bool operator==(const AppConfig& a, const AppConfig& b);
inline bool operator!=(const AppConfig& a, const AppConfig& b) { return !(a == b); }

using ParamValue = std::variant<double, std::string, std::vector<std::string>>;

enum class ParamKind { Number, Integer, Enum, Text, Language, List };

struct ParamDesc {
    const char* key;
    ParamKind kind;
    double min;
    double max;
    const char* choices;
    bool hot;
    const char* cliOption;
    const char* legacyKey;
    bool isState;
    ParamValue (*get)(const AppConfig&);
    void (*set)(AppConfig&, const ParamValue&);
};

const std::vector<ParamDesc>& params();
const ParamDesc* findParam(const std::string& key);

AppConfig defaultConfig();
ParamValue getValue(const AppConfig& cfg, const ParamDesc& d);
std::string toText(const ParamValue& v);

class ConfigError : public LocalizedError {
public:
    using LocalizedError::LocalizedError;
};

struct Issue {
    enum class Severity { Warning, Error };
    Severity severity = Severity::Warning;
    Source source = Source::Default;
    std::string where;
    std::string key;
    Message message;
};

bool hasErrors(const std::vector<Issue>& issues);

void validateValue(const ParamDesc& d, const ParamValue& v);

struct Entry {
    ParamValue value;
    std::string where;
};

struct Layer {
    std::map<std::string, Entry> values;
    std::vector<Issue> issues;
    int fromVersion = kSchemaVersion;
    bool migrated = false;
};

struct TextEntry {
    std::string key;
    std::string text;
    std::string where;
};

int detectSchemaVersion(const json::Value& root);

json::Value migrate(const json::Value& root, int fromVersion);

Layer parseLayer(const json::Value& root, Source src, const std::string& where);

Layer parseTextLayer(const std::vector<TextEntry>& entries, Source src);

struct Origin {
    Source source = Source::Default;
    std::string where;
};

struct Resolved {
    AppConfig value;
    std::map<std::string, Origin> origins;

    Resolved();
};

std::vector<Issue> applyLayer(Resolved& target, const Layer& layer, Source src);

std::vector<Issue> mergeInto(Resolved& target, const json::Value& layerJson, Source src,
                             const std::string& where = std::string());

json::Value toUserJson(const std::map<std::string, Entry>& user, const AppConfig& base);
std::string serializeUserLayer(const std::map<std::string, Entry>& user, const AppConfig& base);

struct SourceInfo {
    Source source;
    std::string description;
    std::string state;
};

std::string formatReport(const Resolved& r, const std::string& profile, const std::vector<SourceInfo>& sources);

struct ProfileChoice {
    std::string name;
    std::optional<Issue> issue;
};
ProfileChoice chooseProfile(const std::optional<std::string>& cli);
bool isKnownProfile(const std::string& name);

}
