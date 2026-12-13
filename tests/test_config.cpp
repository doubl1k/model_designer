#include <cstdio>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <sstream>

#include "Camera.h"
#include "Config.h"
#include "ConfigStore.h"
#include "SampleScenes.h"
#include "Scene.h"
#include "SceneSerializer.h"

using namespace config;

namespace {

int g_checks = 0, g_failed = 0;

#define CHECK(cond)                                                                     \
    do {                                                                                \
        ++g_checks;                                                                     \
        if (!(cond)) {                                                                  \
            ++g_failed;                                                                 \
            std::printf("    FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);              \
        }                                                                               \
    } while (0)

std::map<std::string, std::function<void()>>& registry() {
    static std::map<std::string, std::function<void()>> r;
    return r;
}
std::vector<std::string>& order() {
    static std::vector<std::string> o;
    return o;
}
struct Reg {
    Reg(const char* n, std::function<void()> f) {
        registry()[n] = std::move(f);
        order().push_back(n);
    }
};
#define TEST(name)                         \
    void name();                           \
    Reg reg_##name(#name, name);           \
    void name()

Layer fileLayer(const std::string& text, Source s, const std::string& where) {
    return parseLayer(json::parse(text), s, where);
}

double fov(const ConfigStore& st) { return st.live().value.camera.fovYDeg; }
Source fovSource(const ConfigStore& st) { return st.live().origins.at("camera.fovYDeg").source; }

ConfigStore makeStack(bool file, bool cli) {
    ConfigStore st;
    if (file) st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":60}})", false);
    else st.loadUserStartup("", true);
    if (cli) st.setLayer(Source::Cli, parseTextLayer({{"camera.fovYDeg", "80", "--fov"}}, Source::Cli));
    st.commitInitial();
    return st;
}

bool hasKey(const std::vector<Issue>& v, const std::string& key) {
    for (const Issue& i : v)
        if (i.key == key) return true;
    return false;
}
bool hasMsg(const std::vector<Issue>& v, const std::string& msgKey) {
    for (const Issue& i : v)
        if (i.message.key() == msgKey) return true;
    return false;
}

TEST(merge_priority_cli_wins) {
    ConfigStore st = makeStack(true, true);
    CHECK(fov(st) == 80);
    CHECK(fovSource(st) == Source::Cli);
    CHECK(st.live().origins.at("camera.fovYDeg").where == "--fov");
}
TEST(merge_priority_file_without_cli) {
    ConfigStore st = makeStack(true, false);
    CHECK(fov(st) == 60);
    CHECK(fovSource(st) == Source::User);
}
TEST(save_does_not_leak_cli) {
    ConfigStore st = makeStack(false, true);
    CHECK(fov(st) == 80);
    CHECK(st.serializeUser().find("fovYDeg") == std::string::npos);
}
TEST(merge_priority_default_without_file) {
    ConfigStore st = makeStack(false, false);
    CHECK(fov(st) == 45);
    CHECK(fovSource(st) == Source::Default);
}
TEST(merge_four_layers_corporate) {

    ConfigStore st;
    st.setLayer(Source::App, fileLayer(R"({"schemaVersion":1,"camera":{"fovYDeg":55},"grid":{"step":20}})", Source::App, "dept.json"));
    st.setLayer(Source::Profile, fileLayer(R"({"schemaVersion":1,"camera":{"fovYDeg":50}})", Source::Profile, "profile.json"));
    st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":60}})", false);
    st.commitInitial();
    CHECK(fov(st) == 60);
    CHECK(st.live().value.grid.step == 20);
    CHECK(st.live().origins.at("grid.step").source == Source::App);
}
TEST(missing_key_uses_default) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":60}})", false);
    st.commitInitial();
    CHECK(st.live().value.animation.fps == 60);
    CHECK(st.live().value.logging.level == "info");
}

TEST(wrong_type_drops_only_that_key) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":"abc"},"grid":{"step":25}})", false);
    st.commitInitial();
    CHECK(!info.damaged);
    CHECK(hasKey(info.issues, "camera.fovYDeg"));
    CHECK(fov(st) == 45);
    CHECK(st.live().value.grid.step == 25);
}
TEST(out_of_range_dropped) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":500},"animation":{"fps":0}})", false);
    st.commitInitial();
    CHECK(hasMsg(info.issues, "config.outOfRange"));
    CHECK(fov(st) == 45);
    CHECK(st.live().value.animation.fps == 60);
}
TEST(fps_must_be_integer) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(R"({"schemaVersion":1,"animation":{"fps":30.5}})", false);
    st.commitInitial();
    CHECK(hasMsg(info.issues, "config.expectedInteger"));
    CHECK(st.live().value.animation.fps == 60);
}
TEST(bad_enum_and_language) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(R"({"schemaVersion":1,"logging":{"level":"verbose"},"language":"RU!"})", false);
    st.commitInitial();
    CHECK(hasMsg(info.issues, "config.badChoice"));
    CHECK(hasMsg(info.issues, "config.badLanguage"));
    CHECK(st.live().value.logging.level == "info");
    CHECK(st.live().value.language == "auto");
}
TEST(near_not_less_than_far_rejected) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(R"({"schemaVersion":1,"camera":{"nearPlane":10,"farPlane":10}})", false);
    std::vector<Issue> issues = st.commitInitial();
    CHECK(hasMsg(issues, "config.invariant.planes"));
    CHECK(st.live().value.camera.nearPlane == 0.1);
    CHECK(st.live().value.camera.farPlane == 3000.0);
    (void)info;
}
TEST(min_distance_not_less_than_max_rejected) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"camera":{"minDistance":50,"maxDistance":10}})", false);
    std::vector<Issue> issues = st.commitInitial();
    CHECK(hasMsg(issues, "config.invariant.distances"));
    CHECK(st.live().value.camera.minDistance == 0.5);
}
TEST(grid_step_larger_than_half_size_rejected) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"grid":{"halfSize":5,"step":50}})", false);
    std::vector<Issue> issues = st.commitInitial();
    CHECK(hasMsg(issues, "config.invariant.gridStep"));
    CHECK(st.live().value.grid.halfSize == 100);
}
TEST(grid_too_dense_rejected) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"grid":{"halfSize":10000,"step":0.1}})", false);
    std::vector<Issue> issues = st.commitInitial();
    CHECK(hasMsg(issues, "config.invariant.gridDense"));
}
TEST(invariant_conflict_with_lower_layer) {

    ConfigStore st;
    st.setLayer(Source::App, fileLayer(R"({"schemaVersion":1,"camera":{"maxDistance":20}})", Source::App, "app"));
    st.loadUserStartup(R"({"schemaVersion":1,"camera":{"minDistance":30}})", false);
    std::vector<Issue> issues = st.commitInitial();
    CHECK(hasMsg(issues, "config.invariant.distances"));
    CHECK(st.live().value.camera.minDistance == 0.5);
    CHECK(st.live().value.camera.maxDistance == 20);
}
TEST(unknown_keys_warn_and_comments_ignored) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(
        R"({"schemaVersion":1,"_comment":"hello","camera":{"fovYDeg":50,"bogus":1},"nonsense":true})", false);
    st.commitInitial();
    CHECK(!hasErrors(info.issues));
    CHECK(hasKey(info.issues, "camera.bogus"));
    CHECK(hasKey(info.issues, "nonsense"));
    CHECK(!hasKey(info.issues, "_comment"));
    CHECK(fov(st) == 50);
}
TEST(text_numbers_strict) {
    Layer l = parseTextLayer({{"camera.fovYDeg", "70abc", "--fov"}, {"animation.fps", "30.5", "--fps"}}, Source::Cli);
    CHECK(l.values.empty());
    CHECK(l.issues.size() == 2);
}
TEST(profile_choice) {
    CHECK(chooseProfile(std::nullopt).name == "production");
    CHECK(chooseProfile(std::string("testing")).name == "testing");
    ProfileChoice bad = chooseProfile(std::string("staging"));
    CHECK(bad.name == "production" && bad.issue.has_value());
}

TEST(negative_truncated_json_is_damaged) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":6)", false);
    st.commitInitial();
    CHECK(info.damaged);
    CHECK(hasErrors(info.issues));
    CHECK(info.issues[0].message.key() == "json.parseError");
    CHECK(st.live().value == defaultConfig());
}
TEST(negative_root_not_object_is_damaged) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup("[1,2,3]", false);
    CHECK(info.damaged);
    CHECK(info.issues[0].message.key() == "config.rootNotObject");
}
TEST(negative_newer_schema_is_damaged) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(R"({"schemaVersion":99})", false);
    CHECK(info.damaged);
    CHECK(info.issues[0].message.key() == "config.newerVersion");
}
TEST(negative_empty_file_is_damaged) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup("", false);
    CHECK(info.damaged);
}
TEST(negative_missing_file_is_not_an_error) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup("", true);
    CHECK(!info.damaged && info.issues.empty());
}

TEST(save_defaults_only_gives_minimal_file) {
    ConfigStore st;
    st.loadUserStartup("", true);
    st.commitInitial();
    CHECK(st.serializeUser() == "{\n  \"schemaVersion\": 1\n}\n");
    CHECK(!st.userDiffersFromBase());
}
TEST(save_roundtrip_is_stable) {
    ConfigStore a;
    a.loadUserStartup(R"({"schemaVersion":1,"language":"ru","camera":{"fovYDeg":60,"orbitDegPerPixel":0.5},"recentFiles":["/a.json","/b.json"]})", false);
    a.commitInitial();
    const std::string once = a.serializeUser();

    ConfigStore b;
    b.loadUserStartup(once, false);
    b.commitInitial();
    CHECK(b.serializeUser() == once);
    CHECK(b.live().value == a.live().value);
}
TEST(save_skips_values_equal_to_lower_layers) {
    ConfigStore st;
    st.setLayer(Source::App, fileLayer(R"({"schemaVersion":1,"camera":{"fovYDeg":55}})", Source::App, "app"));
    st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":55},"grid":{"step":20}})", false);
    st.commitInitial();
    const std::string text = st.serializeUser();
    CHECK(text.find("fovYDeg") == std::string::npos);
    CHECK(text.find("\"step\": 20") != std::string::npos);
}
TEST(save_preserves_distribution_defaults) {

    ConfigStore st;
    st.setLayer(Source::App, fileLayer(R"({"schemaVersion":1,"grid":{"step":20},"language":"en"})", Source::App, "app"));
    st.loadUserStartup("", true);
    st.commitInitial();
    Change ch = st.setUserValue("camera.fovYDeg", 70.0);
    CHECK(ch.applied);
    const std::string text = st.serializeUser();
    CHECK(text.find("grid") == std::string::npos && text.find("language") == std::string::npos);
    CHECK(text.find("fovYDeg") != std::string::npos);
}

TEST(migration_v0_to_v1) {
    const std::string v0 = R"({"language":"ru","fov":65,"gridStep":5,"fps":30,"logLevel":"debug","lastOpenDir":"/tmp","recent":["/x.json"]})";
    CHECK(detectSchemaVersion(json::parse(v0)) == 0);

    ConfigStore st;
    StartupInfo info = st.loadUserStartup(v0, false);
    st.commitInitial();
    CHECK(info.migrated && !info.damaged && info.issues.empty());
    const AppConfig& c = st.live().value;
    CHECK(c.language == "ru");
    CHECK(c.camera.fovYDeg == 65 && c.grid.step == 5 && c.animation.fps == 30);
    CHECK(c.logging.level == "debug" && c.paths.lastOpenDir == "/tmp");
    CHECK(c.recentFiles.size() == 1 && c.recentFiles[0] == "/x.json");

    const std::string v1 = st.serializeUser();
    CHECK(v1.find("\"schemaVersion\": 1") != std::string::npos);
    CHECK(v1.find("\"camera\"") != std::string::npos && v1.find("\"fov\"") == std::string::npos);
    CHECK(detectSchemaVersion(json::parse(v1)) == 1);
    ConfigStore again;
    again.loadUserStartup(v1, false);
    again.commitInitial();
    CHECK(again.live().value == c);
}
TEST(migration_invalid_legacy_value_is_reported) {
    ConfigStore st;
    StartupInfo info = st.loadUserStartup(R"({"fov":"wide"})", false);
    CHECK(info.migrated);
    CHECK(hasKey(info.issues, "camera.fovYDeg"));
}
TEST(migration_does_not_touch_scene_data) {

    Scene scene;
    std::vector<RequestPtr> items = generatePerformanceTest();
    items.resize(5);
    scene.reset(items, SceneSettings());
    const std::string sceneBefore = SceneSerializer::toJson(scene);

    ConfigStore st;
    st.loadUserStartup(R"({"fov":70,"gridStep":4})", false);
    st.commitInitial();
    (void)st.serializeUser();

    CHECK(SceneSerializer::toJson(scene) == sceneBefore);
    SceneSerializer::SceneData back = SceneSerializer::fromJson(sceneBefore);
    CHECK(back.items.size() == 5);
    CHECK(back.settings == SceneSettings());

    ConfigStore st2;
    StartupInfo info = st2.loadUserStartup(sceneBefore, false);
    st2.commitInitial();
    CHECK(!info.damaged);
    CHECK(st2.live().value == defaultConfig());
}

TEST(hot_reload_valid_change_applied) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"logging":{"level":"debug"}})", false);
    st.commitInitial();
    auto before = st.snapshot();
    Change ch = st.reloadUser(R"({"schemaVersion":1,"logging":{"level":"error"},"camera":{"fovYDeg":90}})", false);
    CHECK(ch.applied);
    CHECK(st.live().value.logging.level == "error");
    CHECK(fov(st) == 90);
    CHECK(ch.changedKeys.size() == 2);

    CHECK(before->logging.level == "debug" && before->camera.fovYDeg == 45);
    CHECK(st.snapshot() != before);
}
TEST(hot_reload_corrupted_rejected_old_snapshot_kept) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":60}})", false);
    st.commitInitial();
    auto before = st.snapshot();
    Change ch = st.reloadUser(R"({"schemaVersion":1,"camera":{"fovYDeg":9)", false);
    CHECK(!ch.applied && hasErrors(ch.issues));
    CHECK(st.snapshot() == before);
    CHECK(fov(st) == 60);
}
TEST(hot_reload_bad_value_rejects_whole_snapshot) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":60}})", false);
    st.commitInitial();

    Change ch = st.reloadUser(R"({"schemaVersion":1,"camera":{"fovYDeg":70},"animation":{"fps":0}})", false);
    CHECK(!ch.applied);
    CHECK(fov(st) == 60);
}
TEST(hot_reload_invariant_violation_rejected) {
    ConfigStore st;
    st.loadUserStartup("", true);
    st.commitInitial();
    Change ch = st.reloadUser(R"({"schemaVersion":1,"camera":{"nearPlane":9,"farPlane":10.5,"minDistance":5,"maxDistance":2}})", false);
    CHECK(!ch.applied);
}
TEST(hot_reload_file_removed_resets_to_base) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"camera":{"fovYDeg":60}})", false);
    st.commitInitial();
    Change ch = st.reloadUser("", true);
    CHECK(ch.applied && fov(st) == 45);
}
TEST(hot_reload_restart_only_param_not_applied) {
    ConfigStore st;
    st.loadUserStartup("", true);
    st.commitInitial();
    CHECK(st.live().value.graphics.msaaSamples == 4);
    Change ch = st.reloadUser(R"({"schemaVersion":1,"graphics":{"msaaSamples":8},"camera":{"fovYDeg":50}})", false);
    CHECK(ch.applied);
    CHECK(ch.restartKeys.size() == 1 && ch.restartKeys[0] == "graphics.msaaSamples");
    CHECK(st.live().value.graphics.msaaSamples == 4);
    CHECK(fov(st) == 50);
    CHECK(st.pendingRestart().size() == 1);

    CHECK(st.serializeUser().find("\"msaaSamples\": 8") != std::string::npos);
}
TEST(hot_reload_startup_value_of_restart_param_applies_at_start) {
    ConfigStore st;
    st.loadUserStartup(R"({"schemaVersion":1,"graphics":{"msaaSamples":2}})", false);
    st.commitInitial();
    CHECK(st.live().value.graphics.msaaSamples == 2);
}
TEST(hot_reload_warnings_do_not_reject) {
    ConfigStore st;
    st.loadUserStartup("", true);
    st.commitInitial();
    Change ch = st.reloadUser(R"({"schemaVersion":1,"camera":{"fovYDeg":55,"mystery":1}})", false);
    CHECK(ch.applied && !ch.issues.empty() && !hasErrors(ch.issues));
}

TEST(ui_set_value_valid_and_invalid) {
    ConfigStore st;
    st.loadUserStartup("", true);
    st.commitInitial();
    CHECK(st.setUserValue("camera.fovYDeg", 70.0).applied);
    CHECK(fov(st) == 70);
    Change bad = st.setUserValue("camera.fovYDeg", 500.0);
    CHECK(!bad.applied && hasMsg(bad.issues, "config.outOfRange"));
    CHECK(fov(st) == 70);
    CHECK(!st.setUserValue("logging.level", std::string("loud")).applied);
    CHECK(!st.setUserValue("no.such", 1.0).applied);
}
TEST(ui_set_value_breaking_invariant_rejected) {
    ConfigStore st;
    st.loadUserStartup("", true);
    st.commitInitial();
    Change ch = st.setUserValue("camera.minDistance", 99.0);
    CHECK(ch.applied);
    Change bad = st.setUserValue("grid.step", 500.0);
    CHECK(!bad.applied);
    CHECK(st.live().value.grid.step == 10);
}
TEST(ui_set_value_overridden_by_cli_is_reported) {
    ConfigStore st = makeStack(false, true);
    Change ch = st.setUserValue("camera.fovYDeg", 55.0);
    CHECK(ch.applied);
    CHECK(ch.overriddenBy && ch.overriddenBy->source == Source::Cli);
    CHECK(fov(st) == 80);
    CHECK(st.serializeUser().find("\"fovYDeg\": 55") != std::string::npos);
}
TEST(ui_reset_keeps_state) {
    ConfigStore st;
    st.loadUserStartup("", true);
    st.commitInitial();
    st.setUserValue("camera.fovYDeg", 70.0);
    st.setUserValue("recentFiles", std::vector<std::string>{"/a.json"});
    st.resetUser(true);
    CHECK(fov(st) == 45);
    CHECK(st.live().value.recentFiles.size() == 1);
    st.resetUser(false);
    CHECK(st.live().value.recentFiles.empty());
}
TEST(recent_files_limit) {
    Layer l = fileLayer(R"({"schemaVersion":1,"recentFiles":["1","2","3","4","5","6","7","8","9","10","11","12"]})", Source::User, "u");
    CHECK(l.values.at("recentFiles").value == ParamValue(std::vector<std::string>{"1","2","3","4","5","6","7","8","9","10"}));
    CHECK(hasMsg(l.issues, "config.listTruncated"));
}

TEST(report_lists_origin_of_each_value) {
    ConfigStore st = makeStack(true, true);
    std::string rep = formatReport(st.live(), "development",
                                   {{Source::Default, "built into the program", "always"}, {Source::User, "/tmp/config.json", "loaded"}});
    CHECK(rep.find("camera.fovYDeg") != std::string::npos);
    CHECK(rep.find("[command line: --fov]") != std::string::npos);
    CHECK(rep.find("[default]") != std::string::npos);
    CHECK(rep.find("(restart required)") != std::string::npos);
}
TEST(param_table_is_consistent) {
    std::set<std::string> keys, clis;
    for (const ParamDesc& d : params()) {
        CHECK(keys.insert(d.key).second);
        if (d.cliOption) CHECK(clis.insert(d.cliOption).second);
        CHECK(d.get != nullptr && d.set != nullptr);
        validateValue(d, getValue(defaultConfig(), d));
    }
}

std::string slurp(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

TEST(shipped_config_files_are_valid) {

    Layer app = parseLayer(json::parse(slurp("config/default.json")), Source::App, "default.json");
    CHECK(app.issues.empty());
    Resolved r;
    applyLayer(r, app, Source::App);
    CHECK(r.value == defaultConfig());
    for (const char* name : {"development", "testing", "production"}) {
        Layer p = parseLayer(json::parse(slurp(std::string("config/profile.") + name + ".json")), Source::Profile, name);
        CHECK(p.issues.empty() && !p.values.empty());
    }
    Layer ex = parseLayer(json::parse(slurp("config/user.example.json")), Source::User, "user.example.json");
    CHECK(ex.issues.empty());
}

TEST(camera_uses_config_values) {
    OrbitCamera cam;
    CHECK(cam.zoomFactor == 0.9f && cam.minDistance == OrbitCamera::kMinDistance);
    CameraConfig c;
    c.fovYDeg = 70; c.minDistance = 5; c.maxDistance = 50; c.zoomFactor = 0.5; c.orbitDegPerPixel = 1.0;
    cam.distance = 400;
    cam.applyConfig(c);
    CHECK(cam.fovYDeg == 70.0f);
    CHECK(cam.distance == 50.0f);
    cam.zoom(1);
    CHECK(cam.distance == 25.0f);
    float yaw = cam.yawDeg;
    cam.orbit(10, 0);
    CHECK(cam.yawDeg == yaw - 10.0f);
}

}

int main(int argc, char** argv) {
    const std::string only = argc > 1 ? argv[1] : "";
    int ran = 0, failedTests = 0;
    for (const std::string& name : order()) {
        if (!only.empty() && name != only) continue;
        const int before = g_failed;
        try {
            registry()[name]();
        } catch (const std::exception& e) {
            ++g_failed;
            std::printf("    EXCEPTION %s\n", e.what());
        }
        const bool ok = g_failed == before;
        std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", name.c_str());
        ++ran;
        if (!ok) ++failedTests;
    }
    std::printf("\n%d tests, %d checks, %d failed checks\n", ran, g_checks, g_failed);
    return failedTests == 0 ? 0 : 1;
}
