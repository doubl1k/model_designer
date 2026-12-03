#include "ConfigStore.h"

#include <algorithm>

namespace config {

namespace {

Issue userIssue(const std::string& where, const std::string& key, Message m) {
    Issue i;
    i.severity = Issue::Severity::Error;
    i.source = Source::User;
    i.where = where;
    i.key = key;
    i.message = std::move(m);
    return i;
}

std::vector<Issue> onlyUser(const std::vector<Issue>& all) {
    std::vector<Issue> out;
    for (const Issue& i : all)
        if (i.source == Source::User) out.push_back(i);
    return out;
}

bool hasUserErrors(const std::vector<Issue>& issues) {
    return std::any_of(issues.begin(), issues.end(), [](const Issue& i) {
        return i.source == Source::User && i.severity == Issue::Severity::Error;
    });
}

}

ConfigStore::ConfigStore() : snapshot_(std::make_shared<const AppConfig>(live_.value)) {}

void ConfigStore::setLayer(Source src, Layer layer) { fixed_[src] = std::move(layer); }

Resolved ConfigStore::resolveWith(const Layer& user, std::vector<Issue>* issues) const {
    Resolved r;
    const auto apply = [&](Source s, const Layer& l) {
        std::vector<Issue> got = applyLayer(r, l, s);
        if (issues) issues->insert(issues->end(), got.begin(), got.end());
    };
    for (Source s : {Source::App, Source::Profile}) {
        const auto it = fixed_.find(s);
        if (it != fixed_.end()) apply(s, it->second);
    }
    apply(Source::User, user);
    const auto cli = fixed_.find(Source::Cli);
    if (cli != fixed_.end()) apply(Source::Cli, cli->second);
    return r;
}

Resolved ConfigStore::baseResolved() const {
    Resolved r;
    for (Source s : {Source::App, Source::Profile}) {
        const auto it = fixed_.find(s);
        if (it != fixed_.end()) applyLayer(r, it->second, s);
    }
    return r;
}

StartupInfo ConfigStore::loadUserStartup(const std::string& text, bool missing) {
    StartupInfo info;
    user_ = Layer();
    if (missing) return info;
    try {
        user_ = parseLayer(json::parse(text), Source::User, userWhere_);
        info.migrated = user_.migrated;
        info.issues = user_.issues;
    } catch (const LocalizedError& e) {
        user_ = Layer();
        info.damaged = true;
        info.issues.push_back(userIssue(userWhere_, std::string(), e.message()));
    }
    return info;
}

std::vector<Issue> ConfigStore::commitInitial() {
    std::vector<Issue> issues;
    live_ = resolveWith(user_, &issues);
    snapshot_ = std::make_shared<const AppConfig>(live_.value);
    pendingRestart_.clear();
    started_ = true;
    return issues;
}

Change ConfigStore::commit(Resolved next, std::vector<Issue> issues) {
    Change ch;
    ch.issues = std::move(issues);

    for (const ParamDesc& d : params()) {
        if (d.hot) continue;
        if (getValue(next.value, d) == getValue(live_.value, d)) continue;
        ch.restartKeys.push_back(d.key);
        d.set(next.value, getValue(live_.value, d));
        next.origins[d.key] = live_.origins.at(d.key);
    }
    for (const ParamDesc& d : params())
        if (getValue(next.value, d) != getValue(live_.value, d)) ch.changedKeys.push_back(d.key);

    live_ = std::move(next);
    snapshot_ = std::make_shared<const AppConfig>(live_.value);
    pendingRestart_ = ch.restartKeys;
    ch.applied = true;
    return ch;
}

Change ConfigStore::reloadUser(const std::string& text, bool missing) {
    Change rejected;
    Layer layer;
    if (!missing) {
        try {
            layer = parseLayer(json::parse(text), Source::User, userWhere_);
        } catch (const LocalizedError& e) {
            rejected.issues.push_back(userIssue(userWhere_, std::string(), e.message()));
            return rejected;
        }
        if (hasErrors(layer.issues)) {
            rejected.issues = layer.issues;
            return rejected;
        }
    }
    std::vector<Issue> issues;
    Resolved next = resolveWith(layer, &issues);
    if (hasUserErrors(issues)) {
        rejected.issues = issues;
        return rejected;
    }
    Change ch = commit(std::move(next), onlyUser(issues));
    user_ = std::move(layer);
    return ch;
}

Change ConfigStore::setUserValue(const std::string& key, const ParamValue& value) {
    Change rejected;
    const ParamDesc* d = findParam(key);
    if (!d) {
        rejected.issues.push_back(userIssue(userWhere_, key, Message("config.unknownKey").arg(key)));
        return rejected;
    }
    try {
        validateValue(*d, value);
    } catch (const ConfigError& e) {
        rejected.issues.push_back(userIssue(userWhere_, key, e.message()));
        return rejected;
    }
    Layer candidate = user_;
    candidate.values[key] = Entry{value, userWhere_};
    std::vector<Issue> issues;
    Resolved next = resolveWith(candidate, &issues);
    if (hasUserErrors(issues)) {
        rejected.issues = issues;
        return rejected;
    }
    const Origin origin = next.origins.at(key);
    Change ch = commit(std::move(next), onlyUser(issues));
    user_ = std::move(candidate);
    if (origin.source > Source::User) ch.overriddenBy = origin;
    return ch;
}

Change ConfigStore::resetUser(bool keepState) {
    Layer candidate = user_;
    for (auto it = candidate.values.begin(); it != candidate.values.end();) {
        const ParamDesc* d = findParam(it->first);
        if (!keepState || !d || !d->isState) it = candidate.values.erase(it);
        else ++it;
    }
    std::vector<Issue> issues;
    Resolved next = resolveWith(candidate, &issues);
    Change ch = commit(std::move(next), onlyUser(issues));
    user_ = std::move(candidate);
    return ch;
}

std::string ConfigStore::serializeUser() const { return serializeUserLayer(user_.values, baseResolved().value); }

bool ConfigStore::userDiffersFromBase() const {
    const AppConfig base = baseResolved().value;
    for (const auto& kv : user_.values) {
        const ParamDesc* d = findParam(kv.first);
        if (d && kv.second.value != getValue(base, *d)) return true;
    }
    return false;
}

}
