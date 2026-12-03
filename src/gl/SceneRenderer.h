#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <QMatrix4x4>
#include <QOpenGLExtraFunctions>
#include <QOpenGLFramebufferObject>
#include <QSize>
#include <QVector3D>
#include <QVector4D>

#include "GLPrimitive.h"
#include "GLPrimitives.h"
#include "ShaderManager.h"
#include "core/Scene.h"

class SceneRenderer : protected QOpenGLExtraFunctions {
public:
    struct Frame {
        QMatrix4x4 view;
        QMatrix4x4 projection;
        QVector3D cameraPos;
        double animationFrames = 0.0;
        float gridHalfSize = 0.0f;
        float gridStep = 0.0f;
        int selectedId = 0;
        QSize size;
    };

    SceneRenderer() = default;
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    void initialize();
    bool isInitialized() const { return initialized_; }

    void sync(const Scene& scene);

    void render(const Frame& frame);

    int pick(const Frame& frame, int x, int y);

    void release();

    std::size_t itemCount() const { return items_.size(); }
    std::size_t sharedGeometryCount() const;

private:
    struct Item {
        std::unique_ptr<GLPrimitive> primitive;
        std::string geometryKey;
        unsigned version = 0;
        bool valid = false;
        QVector3D position, rotation, rotationSpeed, scale{1, 1, 1};
        QVector4D color{1, 1, 1, 1};
    };
    struct SharedBuffers {
        std::weak_ptr<BufferObject> vbo;
        std::weak_ptr<BufferObject> ebo;
    };

    void updateItem(Item& item, const Request& request);
    std::unique_ptr<GLPrimitive> makePrimitive(const Request& request) const;
    QMatrix4x4 modelMatrix(const Item& item, double animationFrames) const;
    void setFrameUniforms(ShaderManager& shader, const Frame& frame);
    void buildGrid(float halfSize, float step);
    void drawGrid(const Frame& frame);
    void drawItems(const Frame& frame, bool idPass);
    void prepareState();

    bool initialized_ = false;
    std::unique_ptr<ShaderManager> litShader_;
    std::unique_ptr<ShaderManager> flatShader_;

    std::unordered_map<int, Item> items_;
    std::vector<int> order_;
    std::unordered_map<std::string, SharedBuffers> geometryCache_;

    SceneSettings settings_;
    unsigned lastRevision_ = 0;
    unsigned lastStructure_ = 0;
    bool everSynced_ = false;

    std::unique_ptr<ArrayObject> gridVao_;
    std::shared_ptr<BufferObject> gridVbo_;
    int gridLineVertices_ = 0;
    float gridHalfSize_ = 0.0f;
    float gridStep_ = 0.0f;

    std::unique_ptr<GLStar2D> lightMarker_;
    std::unique_ptr<QOpenGLFramebufferObject> idFbo_;
};
