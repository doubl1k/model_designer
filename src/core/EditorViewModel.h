#pragma once

#include <functional>
#include <string>

#include "Camera.h"
#include "Scene.h"
#include "SceneSerializer.h"
#include "Undo.h"

enum EditorChange : unsigned {
    kChangeSelection = 1u,
    kChangeHistory = 2u,
    kChangeDocument = 4u,
    kChangePlayback = 8u
};

class EditorViewModel {
public:
    using Listener = std::function<void(unsigned changeFlags)>;

    EditorViewModel();
    ~EditorViewModel();
    EditorViewModel(const EditorViewModel&) = delete;
    EditorViewModel& operator=(const EditorViewModel&) = delete;

    Scene& scene() { return scene_; }
    const Scene& scene() const { return scene_; }
    const UndoStack& history() const { return history_; }

    void setListener(Listener listener) { listener_ = std::move(listener); }

    int selectedId() const { return selectedId_; }
    RequestPtr selected() const { return scene_.find(selectedId_); }
    void select(int id);

    int createShape(RequestType type, const Vec3& position = {0.0f, 0.0f, 0.0f});
    bool deleteSelected();
    bool deleteObject(int id);

    bool setObjectProperty(int id, const std::string& key, const PropValue& value, bool merge = false);
    bool setSelectedProperty(const std::string& key, const PropValue& value, bool merge = false);
    bool setSceneSetting(const std::string& key, const PropValue& value, bool merge = false);

    void endEdit() { history_.breakMerge(); }

    void undo();
    void redo();
    bool canUndo() const { return history_.canUndo(); }
    bool canRedo() const { return history_.canRedo(); }
    std::string undoText() const { return history_.undoText(); }
    std::string redoText() const { return history_.redoText(); }

    bool beginDrag(const Ray& ray, const Vec3& viewDir);
    void dragTo(const Ray& ray, int axis);
    void endDrag();
    void cancelDrag();
    bool dragging() const { return drag_.active; }

    bool playing() const { return playing_; }
    void setPlaying(bool playing);
    double animationFrames() const { return animationFrames_; }
    void tick(double deltaSeconds);
    void resetAnimation();

    const std::string& filePath() const { return path_; }
    bool dirty() const;
    void newScene();

    SceneSerializer::FileFormat load(const std::string& content, const std::string& path);

    int importContent(const std::string& content);
    std::string serialize() const;
    void markSaved(const std::string& path);
    void loadPerformanceScene();

private:
    class AddCommand;
    class RemoveCommand;
    class SetPropertyCommand;
    class SetSettingCommand;

    struct DragState {
        bool active = false;
        int id = 0;
        Vec3 startPos;
        Vec3 viewDir;
        int axis = -1;  // -1: ещё не задан
        Vec3 anchorPos;
        Vec3 grabOffset;
        float t0 = 0.0f;
    };

    bool anchorDrag(const Ray& ray, int axis);
    void notify(unsigned flags);
    void replaceContent(SceneSerializer::SceneData data, const std::string& path);

    Scene scene_;
    UndoStack history_;
    Listener listener_;
    int selectedId_ = 0;
    bool playing_ = false;
    double animationFrames_ = 0.0;
    std::string path_;
    DragState drag_;
    int sceneListenerToken_ = 0;
};
