#pragma once

#include <functional>
#include <vector>

#include "Requests.h"

struct SceneSettings {
    Vec4 background{0.0f, 191.0f / 255.0f, 1.0f, 1.0f};
    Vec3 lightPosition{0.0f, -20.0f, 10.0f};
    Vec4 lightColor{1.0f, 1.0f, 1.0f, 1.0f};
    float ambientStrength = 0.3f;
    float specularStrength = 0.5f;
    bool showGrid = true;

    bool operator==(const SceneSettings& o) const;
};

const std::vector<PropertyDesc>& sceneSettingsProperties();
bool getSettingValue(const SceneSettings& settings, const std::string& key, PropValue& out);
bool applySettingValue(SceneSettings& settings, const std::string& key, const PropValue& value);

struct SceneEvent {
    enum class Kind {
        Reset,
        Added,
        Removed,
        Changed,
        Settings
    };
    Kind kind = Kind::Reset;
    int id = 0;
    std::string key;
};

class Scene {
public:
    using Listener = std::function<void(const SceneEvent&)>;

    int addListener(Listener listener);
    void removeListener(int token);

    const std::vector<RequestPtr>& items() const { return items_; }
    std::size_t size() const { return items_.size(); }
    RequestPtr find(int id) const;
    int indexOf(int id) const;  // -1, если нет

    void insert(int index, RequestPtr request);
    RequestPtr remove(int id, int* indexOut = nullptr);
    void reset(std::vector<RequestPtr> items, const SceneSettings& settings);

    bool setProperty(int id, const std::string& key, const PropValue& value, PropValue* oldValue = nullptr,
                     PropValue* newValue = nullptr);

    const SceneSettings& settings() const { return settings_; }
    bool setSetting(const std::string& key, const PropValue& value, PropValue* oldValue = nullptr,
                    PropValue* newValue = nullptr);

    unsigned revision() const { return revision_; }
    unsigned structureRevision() const { return structureRevision_; }

private:
    void notify(const SceneEvent& event);

    std::vector<RequestPtr> items_;
    SceneSettings settings_;
    std::vector<std::pair<int, Listener>> listeners_;
    int nextToken_ = 1;
    unsigned revision_ = 0;
    unsigned structureRevision_ = 0;
};
