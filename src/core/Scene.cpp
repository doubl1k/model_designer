#include "Scene.h"

#include <algorithm>

bool SceneSettings::operator==(const SceneSettings& o) const {
    return background == o.background && lightPosition == o.lightPosition && lightColor == o.lightColor &&
           ambientStrength == o.ambientStrength && specularStrength == o.specularStrength &&
           showGrid == o.showGrid;
}

const std::vector<PropertyDesc>& sceneSettingsProperties() {
    static const std::vector<PropertyDesc> props = [] {
        auto make = [](const char* key, const char* label, PropKind kind, float min, float max, float step) {
            PropertyDesc d;
            d.key = key;
            d.label = label;
            d.kind = kind;
            d.group = "scene";
            d.min = min;
            d.max = max;
            d.step = step;
            return d;
        };
        return std::vector<PropertyDesc>{
            make("background", "Цвет фона", PropKind::Color, 0.0f, 1.0f, 0.05f),
            make("lightPosition", "Положение источника света", PropKind::Vec3, -1.0e6f, 1.0e6f, 1.0f),
            make("lightColor", "Цвет света", PropKind::Color, 0.0f, 1.0f, 0.05f),
            make("ambientStrength", "Фоновое освещение", PropKind::Float, 0.0f, 1.0f, 0.05f),
            make("specularStrength", "Блики", PropKind::Float, 0.0f, 1.0f, 0.05f),
            make("showGrid", "Показывать сетку", PropKind::Bool, 0.0f, 1.0f, 1.0f),
        };
    }();
    return props;
}

bool getSettingValue(const SceneSettings& s, const std::string& key, PropValue& out) {
    if (key == "background") out = PropValue::color(s.background);
    else if (key == "lightPosition") out = PropValue::vec3(s.lightPosition);
    else if (key == "lightColor") out = PropValue::color(s.lightColor);
    else if (key == "ambientStrength") out = PropValue::scalar(s.ambientStrength);
    else if (key == "specularStrength") out = PropValue::scalar(s.specularStrength);
    else if (key == "showGrid") out = PropValue::scalar(s.showGrid ? 1.0f : 0.0f);
    else return false;
    return true;
}

bool applySettingValue(SceneSettings& s, const std::string& key, const PropValue& value) {
    if (key == "background") s.background = value.asVec4();
    else if (key == "lightPosition") s.lightPosition = value.asVec3();
    else if (key == "lightColor") s.lightColor = value.asVec4();
    else if (key == "ambientStrength") s.ambientStrength = value.n[0];
    else if (key == "specularStrength") s.specularStrength = value.n[0];
    else if (key == "showGrid") s.showGrid = value.n[0] > 0.5f;
    else return false;
    return true;
}

int Scene::addListener(Listener listener) {
    const int token = nextToken_++;
    listeners_.emplace_back(token, std::move(listener));
    return token;
}

void Scene::removeListener(int token) {
    listeners_.erase(std::remove_if(listeners_.begin(), listeners_.end(),
                                    [token](const auto& entry) { return entry.first == token; }),
                     listeners_.end());
}

void Scene::notify(const SceneEvent& event) {
    ++revision_;
    if (event.kind == SceneEvent::Kind::Reset || event.kind == SceneEvent::Kind::Added ||
        event.kind == SceneEvent::Kind::Removed)
        ++structureRevision_;
    const auto snapshot = listeners_;
    for (const auto& entry : snapshot) entry.second(event);
}

RequestPtr Scene::find(int id) const {
    for (const auto& item : items_)
        if (item->id() == id) return item;
    return nullptr;
}

int Scene::indexOf(int id) const {
    for (std::size_t i = 0; i < items_.size(); ++i)
        if (items_[i]->id() == id) return static_cast<int>(i);
    return -1;
}

void Scene::insert(int index, RequestPtr request) {
    if (!request || indexOf(request->id()) >= 0) return;
    if (index < 0 || index > static_cast<int>(items_.size())) index = static_cast<int>(items_.size());
    items_.insert(items_.begin() + index, request);
    notify({SceneEvent::Kind::Added, request->id(), {}});
}

RequestPtr Scene::remove(int id, int* indexOut) {
    const int index = indexOf(id);
    if (indexOut) *indexOut = index;
    if (index < 0) return nullptr;
    RequestPtr removed = items_[index];
    items_.erase(items_.begin() + index);
    notify({SceneEvent::Kind::Removed, id, {}});
    return removed;
}

void Scene::reset(std::vector<RequestPtr> items, const SceneSettings& settings) {
    items_ = std::move(items);
    settings_ = settings;
    notify({SceneEvent::Kind::Reset, 0, {}});
}

bool Scene::setProperty(int id, const std::string& key, const PropValue& value, PropValue* oldValue,
                        PropValue* newValue) {
    const RequestPtr request = find(id);
    if (!request) return false;
    PropValue before;
    if (!request->getProperty(key, before)) return false;
    if (oldValue) *oldValue = before;

    const unsigned versionBefore = request->version();
    if (!request->setProperty(key, value)) return false;

    if (newValue) request->getProperty(key, *newValue);
    if (request->version() != versionBefore) notify({SceneEvent::Kind::Changed, id, key});
    return true;
}

bool Scene::setSetting(const std::string& key, const PropValue& value, PropValue* oldValue, PropValue* newValue) {
    PropValue before;
    if (!getSettingValue(settings_, key, before)) return false;
    if (oldValue) *oldValue = before;

    PropValue v = value;
    for (const auto& desc : sceneSettingsProperties()) {
        if (desc.key != key) continue;
        if (!sanitizeValue(v, desc)) return false;
    }
    if (newValue) *newValue = v;
    if (v == before) return true;

    applySettingValue(settings_, key, v);
    notify({SceneEvent::Kind::Settings, 0, key});
    return true;
}
