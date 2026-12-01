#include "EditorViewModel.h"

#include "SampleScenes.h"

namespace {

std::string propertyLabel(const Request& request, const std::string& key) {
    const auto desc = request.findProperty(key);
    return desc ? desc->label : key;
}

std::string settingLabel(const std::string& key) {
    for (const auto& d : sceneSettingsProperties())
        if (d.key == key) return d.label;
    return key;
}

Vec3 axisDirection(int axis) {
    return axis == 1 ? Vec3{1, 0, 0} : axis == 2 ? Vec3{0, 1, 0} : Vec3{0, 0, 1};
}

}  // namespace


class EditorViewModel::AddCommand : public Command {
public:
    AddCommand(EditorViewModel* vm, std::vector<RequestPtr> items, std::string text)
        : vm_(vm), items_(std::move(items)), text_(std::move(text)) {}

    void redo() override {
        for (const auto& item : items_) vm_->scene_.insert(-1, item);
        if (!items_.empty()) vm_->select(items_.back()->id());
    }
    void undo() override {
        for (auto it = items_.rbegin(); it != items_.rend(); ++it) vm_->scene_.remove((*it)->id());
        vm_->select(0);
    }
    std::string text() const override { return text_; }

private:
    EditorViewModel* vm_;
    std::vector<RequestPtr> items_;
    std::string text_;
};

class EditorViewModel::RemoveCommand : public Command {
public:
    RemoveCommand(EditorViewModel* vm, RequestPtr item, int index)
        : vm_(vm), item_(std::move(item)), index_(index) {}

    void redo() override {
        vm_->scene_.remove(item_->id());
        vm_->select(0);
    }
    void undo() override {
        vm_->scene_.insert(index_, item_);
        vm_->select(item_->id());
    }
    std::string text() const override { return "Удалить: " + item_->name; }

private:
    EditorViewModel* vm_;
    RequestPtr item_;
    int index_;
};

class EditorViewModel::SetPropertyCommand : public Command {
public:
    SetPropertyCommand(EditorViewModel* vm, int id, std::string key, PropValue oldValue, PropValue newValue,
                       std::string label)
        : vm_(vm), id_(id), key_(std::move(key)), old_(std::move(oldValue)), new_(std::move(newValue)),
          label_(std::move(label)) {}

    void redo() override { apply(new_); }
    void undo() override { apply(old_); }
    std::string text() const override { return "Изменить: " + label_; }

    bool mergeWith(const Command& other) override {
        const auto* o = dynamic_cast<const SetPropertyCommand*>(&other);
        if (!o || o->id_ != id_ || o->key_ != key_) return false;
        new_ = o->new_;
        return true;
    }

private:
    void apply(const PropValue& v) {
        vm_->scene_.setProperty(id_, key_, v);
        vm_->select(id_);
    }

    EditorViewModel* vm_;
    int id_;
    std::string key_;
    PropValue old_, new_;
    std::string label_;
};

class EditorViewModel::SetSettingCommand : public Command {
public:
    SetSettingCommand(EditorViewModel* vm, std::string key, PropValue oldValue, PropValue newValue)
        : vm_(vm), key_(std::move(key)), old_(std::move(oldValue)), new_(std::move(newValue)) {}

    void redo() override { apply(new_); }
    void undo() override { apply(old_); }
    std::string text() const override { return "Изменить сцену: " + settingLabel(key_); }

    bool mergeWith(const Command& other) override {
        const auto* o = dynamic_cast<const SetSettingCommand*>(&other);
        if (!o || o->key_ != key_) return false;
        new_ = o->new_;
        return true;
    }

private:
    void apply(const PropValue& v) {
        vm_->scene_.setSetting(key_, v);
        vm_->select(0);  // свойства сцены показываются, когда ничего не выбрано
    }

    EditorViewModel* vm_;
    std::string key_;
    PropValue old_, new_;
};


EditorViewModel::EditorViewModel() {
    history_.setListener([this] { notify(kChangeHistory | kChangeDocument); });
    sceneListenerToken_ = scene_.addListener([this](const SceneEvent& e) {
        if ((e.kind == SceneEvent::Kind::Removed || e.kind == SceneEvent::Kind::Reset) && selectedId_ != 0 &&
            !scene_.find(selectedId_)) {
            selectedId_ = 0;
            notify(kChangeSelection);
        }
    });
}

EditorViewModel::~EditorViewModel() { scene_.removeListener(sceneListenerToken_); }

void EditorViewModel::notify(unsigned flags) {
    if (listener_) listener_(flags);
}

void EditorViewModel::select(int id) {
    if (id != 0 && !scene_.find(id)) id = 0;
    if (id == selectedId_) return;
    selectedId_ = id;
    notify(kChangeSelection);
}

int EditorViewModel::createShape(RequestType type, const Vec3& position) {
    RequestPtr request = makeDefaultRequest(type);
    if (!request) return 0;
    request->coordinates = position;
    const int id = request->id();
    history_.push(std::make_unique<AddCommand>(this, std::vector<RequestPtr>{request}, "Добавить: " + request->name));
    return id;
}

bool EditorViewModel::deleteObject(int id) {
    const int index = scene_.indexOf(id);
    if (index < 0) return false;
    if (drag_.active) cancelDrag();
    history_.push(std::make_unique<RemoveCommand>(this, scene_.find(id), index));
    return true;
}

bool EditorViewModel::deleteSelected() { return deleteObject(selectedId_); }

bool EditorViewModel::setObjectProperty(int id, const std::string& key, const PropValue& value, bool merge) {
    const RequestPtr request = scene_.find(id);
    if (!request) return false;
    PropValue before;
    if (!request->getProperty(key, before)) return false;

    const auto desc = request->findProperty(key);
    PropValue after = value;
    if (!desc || !sanitizeValue(after, *desc)) return false;
    if (after == before) return true;

    history_.push(std::make_unique<SetPropertyCommand>(this, id, key, before, after, propertyLabel(*request, key)),
                  merge);
    return true;
}

bool EditorViewModel::setSelectedProperty(const std::string& key, const PropValue& value, bool merge) {
    return setObjectProperty(selectedId_, key, value, merge);
}

bool EditorViewModel::setSceneSetting(const std::string& key, const PropValue& value, bool merge) {
    PropValue before;
    if (!getSettingValue(scene_.settings(), key, before)) return false;
    PropValue after = value;
    for (const auto& desc : sceneSettingsProperties())
        if (desc.key == key && !sanitizeValue(after, desc)) return false;
    if (after == before) return true;

    history_.push(std::make_unique<SetSettingCommand>(this, key, before, after), merge);
    return true;
}

void EditorViewModel::undo() {
    if (drag_.active) cancelDrag();
    history_.undo();
}

void EditorViewModel::redo() {
    if (drag_.active) cancelDrag();
    history_.redo();
}


bool EditorViewModel::anchorDrag(const Ray& ray, int axis) {
    const RequestPtr obj = scene_.find(drag_.id);
    if (!obj) return false;
    const Vec3 pos = obj->coordinates;
    if (axis == 0) {
        Vec3 hit;
        if (!intersectRayPlane(ray, pos, drag_.viewDir, hit)) return false;
        drag_.grabOffset = pos - hit;
    } else {
        float t = 0.0f;
        if (!closestParamOnLine(ray, pos, axisDirection(axis), t)) return false;
        drag_.t0 = t;
    }
    drag_.anchorPos = pos;
    drag_.axis = axis;
    return true;
}

bool EditorViewModel::beginDrag(const Ray& ray, const Vec3& viewDir) {
    const RequestPtr obj = selected();
    if (!obj) return false;
    drag_ = DragState{};
    drag_.id = obj->id();
    drag_.startPos = obj->coordinates;
    drag_.viewDir = normalized(viewDir);
    if (!anchorDrag(ray, 0)) return false;
    drag_.active = true;
    return true;
}

void EditorViewModel::dragTo(const Ray& ray, int axis) {
    if (!drag_.active) return;
    if (axis != drag_.axis) {
        anchorDrag(ray, axis);
        return;
    }
    Vec3 newPos;
    if (axis == 0) {
        Vec3 hit;
        if (!intersectRayPlane(ray, drag_.anchorPos, drag_.viewDir, hit)) return;
        newPos = hit + drag_.grabOffset;
    } else {
        float t = 0.0f;
        if (!closestParamOnLine(ray, drag_.anchorPos, axisDirection(axis), t)) return;
        newPos = drag_.anchorPos + axisDirection(axis) * (t - drag_.t0);
    }
    scene_.setProperty(drag_.id, "position", PropValue::vec3(newPos));
}

void EditorViewModel::endDrag() {
    if (!drag_.active) return;
    drag_.active = false;
    const RequestPtr obj = scene_.find(drag_.id);
    if (!obj) return;
    const Vec3 finalPos = obj->coordinates;
    if (finalPos == drag_.startPos) return;

    history_.push(std::make_unique<SetPropertyCommand>(this, drag_.id, "position", PropValue::vec3(drag_.startPos),
                                                       PropValue::vec3(finalPos), "Позиция"));
}

void EditorViewModel::cancelDrag() {
    if (!drag_.active) return;
    drag_.active = false;
    scene_.setProperty(drag_.id, "position", PropValue::vec3(drag_.startPos));
}

void EditorViewModel::setPlaying(bool playing) {
    if (playing_ == playing) return;
    playing_ = playing;
    notify(kChangePlayback);
}

void EditorViewModel::tick(double deltaSeconds) {
    if (playing_ && deltaSeconds > 0.0) animationFrames_ += deltaSeconds * 60.0;
}

void EditorViewModel::resetAnimation() {
    animationFrames_ = 0.0;
    notify(kChangePlayback);
}

bool EditorViewModel::dirty() const { return !history_.isClean() || (path_.empty() && scene_.size() > 0); }

void EditorViewModel::replaceContent(SceneSerializer::SceneData data, const std::string& path) {
    drag_ = DragState{};
    scene_.reset(std::move(data.items), data.settings);
    history_.clear();
    path_ = path;
    animationFrames_ = 0.0;
    select(0);
    notify(kChangeDocument | kChangeHistory | kChangePlayback);
}

void EditorViewModel::newScene() { replaceContent({}, std::string()); }

SceneSerializer::FileFormat EditorViewModel::load(const std::string& content, const std::string& path) {
    SceneSerializer::SceneData data = SceneSerializer::fromAny(content);
    const auto format = SceneSerializer::detectFormat(content);
    replaceContent(std::move(data), format == SceneSerializer::FileFormat::Json ? path : std::string());
    return format;
}

int EditorViewModel::importContent(const std::string& content) {
    SceneSerializer::SceneData data = SceneSerializer::fromAny(content);
    if (data.items.empty()) return 0;
    const int count = static_cast<int>(data.items.size());
    history_.push(std::make_unique<AddCommand>(this, std::move(data.items), "Импорт фигур: " + std::to_string(count)));
    return count;
}

std::string EditorViewModel::serialize() const { return SceneSerializer::toJson(scene_); }

void EditorViewModel::markSaved(const std::string& path) {
    path_ = path;
    history_.setClean();
    notify(kChangeDocument);
}

void EditorViewModel::loadPerformanceScene() {
    SceneSerializer::SceneData data;
    data.items = generatePerformanceTest();
    replaceContent(std::move(data), std::string());
}
