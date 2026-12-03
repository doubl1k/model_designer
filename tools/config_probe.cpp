#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <thread>

#include "Config.h"
#include "ConfigStore.h"

namespace fs = std::filesystem;
using namespace config;

namespace {

bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

std::string render(const Issue& i) {
    std::string where = i.where.empty() ? sourceName(i.source) : i.where;
    return std::string(i.severity == Issue::Severity::Error ? "ERROR " : "warn  ") + where + ": " + i.message.debugString();
}

Layer loadFixed(Source s, const std::string& path, std::string& state) {
    std::string text;
    if (!readFile(path, text)) {
        state = "absent";
        return Layer();
    }
    try {
        Layer l = parseLayer(json::parse(text), s, path);
        state = "loaded";
        for (const Issue& i : l.issues) std::printf("%s\n", render(i).c_str());
        return l;
    } catch (const LocalizedError& e) {
        state = "DAMAGED, ignored";
        std::printf("ERROR %s: %s\n", path.c_str(), e.message().debugString().c_str());
        return Layer();
    }
}

}

int main(int argc, char** argv) {
    std::string configDir = "config", userPath, profileCli;
    bool print = false;
    int watchSeconds = 0;
    std::vector<TextEntry> cli;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a.rfind("--", 0) != 0) continue;
        const std::size_t eq = a.find('=');
        const std::string name = a.substr(2, eq == std::string::npos ? std::string::npos : eq - 2);
        const std::string value = eq == std::string::npos ? "" : a.substr(eq + 1);
        if (name == "config-dir") configDir = value;
        else if (name == "user" || name == "config") userPath = value;
        else if (name == "profile") profileCli = value;
        else if (name == "print-config") print = true;
        else if (name == "watch") watchSeconds = std::atoi(value.c_str());
        else {
            bool known = false;
            for (const ParamDesc& d : params())
                if (d.cliOption && name == d.cliOption) {
                    cli.push_back({d.key, value, "--" + name});
                    known = true;
                }
            if (!known) std::printf("unknown option --%s\n", name.c_str());
        }
    }

    ConfigStore store;
    std::vector<SourceInfo> sources{{Source::Default, "built into the program", "always"}};

    ProfileChoice profile = chooseProfile(profileCli.empty() ? std::nullopt : std::optional<std::string>(profileCli));
    if (profile.issue) std::printf("%s\n", render(*profile.issue).c_str());

    std::string state;
    const std::string appPath = configDir + "/default.json";
    store.setLayer(Source::App, loadFixed(Source::App, appPath, state));
    sources.push_back({Source::App, appPath, state});
    const std::string profPath = configDir + "/profile." + profile.name + ".json";
    store.setLayer(Source::Profile, loadFixed(Source::Profile, profPath, state));
    sources.push_back({Source::Profile, profPath, state});

    if (userPath.empty()) userPath = "user-config.json";
    store.setUserWhere(userPath);
    std::string userText;
    const bool userMissing = !readFile(userPath, userText);
    StartupInfo info = store.loadUserStartup(userText, userMissing);
    std::string userState = userMissing ? "absent" : "loaded";
    if (info.damaged) {
        const std::string moved = userPath + ".corrupt-demo";
        std::error_code ec;
        fs::rename(userPath, moved, ec);
        userState = "DAMAGED -> moved to " + moved;
    }
    for (const Issue& i : info.issues) std::printf("%s\n", render(i).c_str());
    sources.push_back({Source::User, userPath, userState});

    Layer cliLayer = parseTextLayer(cli, Source::Cli);
    sources.push_back({Source::Cli, "command-line options", cliLayer.values.empty() ? "nothing set" : "in use"});
    store.setLayer(Source::Cli, cliLayer);
    for (const Issue& i : store.commitInitial()) std::printf("%s\n", render(i).c_str());

    if (print) {
        std::printf("%s", formatReport(store.live(), profile.name, sources).c_str());
        return 0;
    }

    std::printf("watching %s for %d s, logging.level=%s\n", userPath.c_str(), watchSeconds,
                store.live().value.logging.level.c_str());
    std::error_code ec;
    auto last = fs::exists(userPath, ec) ? fs::last_write_time(userPath, ec) : fs::file_time_type::min();
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(watchSeconds);
    while (std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        auto now = fs::exists(userPath, ec) ? fs::last_write_time(userPath, ec) : fs::file_time_type::min();
        if (now == last) continue;
        last = now;
        std::printf("[detect]  %s changed\n", userPath.c_str());
        std::string text;
        const bool missing = !readFile(userPath, text);
        const std::string oldLevel = store.live().value.logging.level;
        Change ch = store.reloadUser(text, missing);
        for (const Issue& i : ch.issues) std::printf("[issue]   %s\n", render(i).c_str());
        if (!ch.applied) {
            std::printf("[reject]  new snapshot rejected, previous settings stay (logging.level=%s)\n", oldLevel.c_str());
            continue;
        }
        std::printf("[apply]   snapshot replaced, changed:");
        for (const auto& k : ch.changedKeys) std::printf(" %s", k.c_str());
        std::printf("\n");
        for (const auto& k : ch.restartKeys) std::printf("[notice]  %s takes effect after restart\n", k.c_str());
        if (store.live().value.logging.level != oldLevel)
            std::printf("[log]     logging level %s -> %s\n", oldLevel.c_str(), store.live().value.logging.level.c_str());
    }
    return 0;
}
