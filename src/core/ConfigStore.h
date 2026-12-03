#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Config.h"

namespace config {

struct Change {
    bool applied = false;
    std::vector<std::string> changedKeys;
    std::vector<std::string> restartKeys;
    std::vector<Issue> issues;
    std::optional<Origin> overriddenBy;
};

struct StartupInfo {
    bool damaged = false;
    bool migrated = false;
    std::vector<Issue> issues;
};

class ConfigStore {
public:
    ConfigStore();

    void setLayer(Source src, Layer layer);
    void setUserWhere(const std::string& where) { userWhere_ = where; }

    StartupInfo loadUserStartup(const std::string& text, bool missing);

    std::vector<Issue> commitInitial();

    Change reloadUser(const std::string& text, bool missing);

    Change setUserValue(const std::string& key, const ParamValue& value);

    Change resetUser(bool keepState = true);

    std::shared_ptr<const AppConfig> snapshot() const { return snapshot_; }
    const Resolved& live() const { return live_; }
    const std::vector<std::string>& pendingRestart() const { return pendingRestart_; }

    std::string serializeUser() const;
    bool userDiffersFromBase() const;
    const std::map<std::string, Entry>& userValues() const { return user_.values; }
    bool userMigrated() const { return user_.migrated; }

private:
    Resolved resolveWith(const Layer& user, std::vector<Issue>* issues) const;
    Resolved baseResolved() const;
    Change commit(Resolved next, std::vector<Issue> issues);

    std::map<Source, Layer> fixed_;
    Layer user_;
    std::string userWhere_ = "user file";
    Resolved live_;
    std::shared_ptr<const AppConfig> snapshot_;
    std::vector<std::string> pendingRestart_;
    bool started_ = false;
};

}
