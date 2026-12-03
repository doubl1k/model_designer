#include "SceneRenderer.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>

#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>

namespace {

QVector3D toQ(const Vec3& v) { return QVector3D(v.x, v.y, v.z); }
QVector4D toQ(const Vec4& v) { return QVector4D(v.x, v.y, v.z, v.w); }

constexpr float kGridHalfSize = 100.0f;
constexpr float kGridStep = 10.0f;

QVector4D idToColor(int id) {
    return QVector4D(static_cast<float>(id & 0xFF) / 255.0f, static_cast<float>((id >> 8) & 0xFF) / 255.0f,
                     static_cast<float>((id >> 16) & 0xFF) / 255.0f, 1.0f);
}

}  // namespace

SceneRenderer::~SceneRenderer() { release(); }

void SceneRenderer::initialize() {
    if (initialized_) return;
    initializeOpenGLFunctions();

    litShader_ = std::make_unique<ShaderManager>(QStringLiteral(":/shaders/NormalVertexShader.vert"),
                                                 QStringLiteral(":/shaders/NormalFragmentShader.frag"));
    flatShader_ = std::make_unique<ShaderManager>(QStringLiteral(":/shaders/NormalVertexShader.vert"),
                                                  QStringLiteral(":/shaders/FlatFragmentShader.frag"));

    buildGrid(kGridHalfSize, kGridStep);

    lightMarker_ = std::make_unique<GLStar2D>(1.5f, 0.8f);
    lightMarker_->load();

    initialized_ = true;
}

void SceneRenderer::buildGrid(float halfSize, float step) {
    gridHalfSize_ = halfSize;
    gridStep_ = step;
    gridVao_.reset();
    gridVbo_.reset();

    std::vector<float> vertices;
    auto addVertex = [&](float x, float y, float z) {
        const float v[6] = {x, y, z, 0.0f, 1.0f, 0.0f};
        vertices.insert(vertices.end(), v, v + 6);
    };
    for (float t = -halfSize; t <= halfSize + 0.001f; t += step) {
        addVertex(t, 0.0f, -halfSize);
        addVertex(t, 0.0f, halfSize);
        addVertex(-halfSize, 0.0f, t);
        addVertex(halfSize, 0.0f, t);
    }
    gridLineVertices_ = static_cast<int>(vertices.size() / 6);
    addVertex(0.0f, 0.0f, 0.0f);  // ось X
    addVertex(halfSize, 0.0f, 0.0f);
    addVertex(0.0f, 0.0f, 0.0f);  // ось Y
    addVertex(0.0f, halfSize * 0.3f, 0.0f);
    addVertex(0.0f, 0.0f, 0.0f);  // ось Z
    addVertex(0.0f, 0.0f, halfSize);

    gridVao_ = std::make_unique<ArrayObject>();
    gridVao_->activate();
    gridVbo_ = std::make_shared<BufferObject>(BufferType::ArrayBuffer);
    gridVbo_->setData(vertices, BufferHint::StaticDraw);
    gridVao_->attribPointer(0, 3, 6 * sizeof(float), 0);
    gridVao_->attribPointer(1, 3, 6 * sizeof(float), 3 * sizeof(float));
    gridVao_->attachBuffer(gridVbo_);
    gridVao_->deactivate();
    gridVbo_->deactivate();
}

void SceneRenderer::release() {
    // Cначала фигуры, потом кэш и шейдеры.
    items_.clear();
    order_.clear();
    geometryCache_.clear();
    lightMarker_.reset();
    gridVao_.reset();
    gridVbo_.reset();
    idFbo_.reset();
    litShader_.reset();
    flatShader_.reset();
    initialized_ = false;
    everSynced_ = false;
}

std::size_t SceneRenderer::sharedGeometryCount() const {
    std::size_t alive = 0;
    for (const auto& entry : geometryCache_)
        if (!entry.second.vbo.expired()) ++alive;
    return alive;
}

std::unique_ptr<GLPrimitive> SceneRenderer::makePrimitive(const Request& request) const {
    switch (request.type()) {
        case RequestType::Cube:
            return std::make_unique<GLCube>(static_cast<const CubeRequest&>(request).side);
        case RequestType::Sphere: {
            const auto& r = static_cast<const SphereRequest&>(request);
            return std::make_unique<GLSphere>(r.R, r.slices, r.stacks);
        }
        case RequestType::Cylinder: {
            const auto& r = static_cast<const CylinderRequest&>(request);
            return std::make_unique<GLCylinder>(r.R, r.H, r.segments);
        }
        case RequestType::Torus: {
            const auto& r = static_cast<const TorusRequest&>(request);
            return std::make_unique<GLTorus>(r.R, r.r, r.segments, r.sides);
        }
        case RequestType::Star2D: {
            const auto& r = static_cast<const Star2DRequest&>(request);
            return std::make_unique<GLStar2D>(r.outerRadius, r.innerRadius, r.points, r.thickness);
        }
    }
    return nullptr;
}

void SceneRenderer::updateItem(Item& item, const Request& request) {
    item.position = toQ(request.coordinates);
    item.rotation = toQ(request.rotation);
    item.rotationSpeed = toQ(request.rotationSpeed);
    item.scale = toQ(request.scale);
    item.color = toQ(request.color);
    item.version = request.version();

    const std::string key = request.geometryKey();
    if (item.valid && item.primitive && item.geometryKey == key) return;

    std::unique_ptr<GLPrimitive> primitive = makePrimitive(request);
    if (!primitive) return;

    const auto cached = geometryCache_.find(key);
    if (cached != geometryCache_.end()) {
        primitive->vbo = cached->second.vbo.lock();
        primitive->ebo = cached->second.ebo.lock();
        if (!primitive->vbo || !primitive->ebo) {
            primitive->vbo.reset();
            primitive->ebo.reset();
        }
    }
    primitive->load();
    geometryCache_[key] = SharedBuffers{primitive->vbo, primitive->ebo};

    item.primitive = std::move(primitive);
    item.geometryKey = key;
    item.valid = true;
}

void SceneRenderer::sync(const Scene& scene) {
    if (!initialized_) return;
    if (everSynced_ && scene.revision() == lastRevision_) return;

    settings_ = scene.settings();

    if (!everSynced_ || scene.structureRevision() != lastStructure_) {
        std::unordered_set<int> alive;
        order_.clear();
        order_.reserve(scene.size());
        for (const auto& request : scene.items()) {
            alive.insert(request->id());
            order_.push_back(request->id());
            items_.try_emplace(request->id());
        }
        for (auto it = items_.begin(); it != items_.end();) {
            if (alive.count(it->first)) ++it;
            else it = items_.erase(it);
        }
        for (auto it = geometryCache_.begin(); it != geometryCache_.end();) {
            if (it->second.vbo.expired()) it = geometryCache_.erase(it);
            else ++it;
        }
    }

    for (const auto& request : scene.items()) {
        Item& item = items_[request->id()];
        if (!item.valid || item.version != request->version()) updateItem(item, *request);
    }

    lastRevision_ = scene.revision();
    lastStructure_ = scene.structureRevision();
    everSynced_ = true;
}

QMatrix4x4 SceneRenderer::modelMatrix(const Item& item, double animationFrames) const {
    auto angle = [&](float base, float speed) {
        const double a = std::fmod(static_cast<double>(base) + static_cast<double>(speed) * animationFrames, 360.0);
        return static_cast<float>(a);
    };

    QMatrix4x4 model;
    model.translate(item.position);
    model.rotate(angle(item.rotation.x(), item.rotationSpeed.x()), 1.0f, 0.0f, 0.0f);
    model.rotate(angle(item.rotation.y(), item.rotationSpeed.y()), 0.0f, 1.0f, 0.0f);
    model.rotate(angle(item.rotation.z(), item.rotationSpeed.z()), 0.0f, 0.0f, 1.0f);
    model.scale(item.scale);
    return model;
}

void SceneRenderer::prepareState() {
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
}

void SceneRenderer::setFrameUniforms(ShaderManager& shader, const Frame& frame) {
    shader.setUniformMatrix4("view", frame.view);
    shader.setUniformMatrix4("projection", frame.projection);
    shader.setUniform3("cameraPos", frame.cameraPos);
}

void SceneRenderer::drawGrid(const Frame& frame) {
    if (!settings_.showGrid) return;

    const float half = frame.gridHalfSize > 0.0f ? frame.gridHalfSize : kGridHalfSize;
    const float step = frame.gridStep > 0.0f ? frame.gridStep : kGridStep;
    if (half != gridHalfSize_ || step != gridStep_) buildGrid(half, step);

    const float luminance =
        0.299f * settings_.background.x + 0.587f * settings_.background.y + 0.114f * settings_.background.z;
    const float gray = luminance > 0.5f ? 0.25f : 0.75f;

    flatShader_->activateProgram();
    setFrameUniforms(*flatShader_, frame);
    flatShader_->setUniformMatrix4("model", QMatrix4x4());
    flatShader_->setUniformMatrix3("normalMatrix", QMatrix3x3());
    gridVao_->activate();

    flatShader_->setUniform4("aColor", QVector4D(gray, gray, gray, 1.0f));
    glDrawArrays(GL_LINES, 0, gridLineVertices_);

    const int axisStart = gridLineVertices_;
    flatShader_->setUniform4("aColor", QVector4D(0.95f, 0.2f, 0.2f, 1.0f));  // X
    glDrawArrays(GL_LINES, axisStart, 2);
    flatShader_->setUniform4("aColor", QVector4D(0.2f, 0.8f, 0.2f, 1.0f));  // Y
    glDrawArrays(GL_LINES, axisStart + 2, 2);
    flatShader_->setUniform4("aColor", QVector4D(0.25f, 0.4f, 1.0f, 1.0f));  // Z
    glDrawArrays(GL_LINES, axisStart + 4, 2);

    gridVao_->deactivate();
    flatShader_->deactivateProgram();
}

void SceneRenderer::drawItems(const Frame& frame, bool idPass) {
    ShaderManager& shader = idPass ? *flatShader_ : *litShader_;
    shader.activateProgram();
    setFrameUniforms(shader, frame);

    if (!idPass) {
        shader.setUniform3("lightPos", toQ(settings_.lightPosition));
        shader.setUniform4("lightColor", toQ(settings_.lightColor));
        shader.setUniform1("ambientStrength", settings_.ambientStrength);
        shader.setUniform1("specularStrength", settings_.specularStrength);
    }

    for (int id : order_) {
        const auto it = items_.find(id);
        if (it == items_.end() || !it->second.primitive) continue;
        const Item& item = it->second;

        const QMatrix4x4 model = modelMatrix(item, frame.animationFrames);
        shader.setUniformMatrix4("model", model);
        shader.setUniformMatrix3("normalMatrix", model.normalMatrix());
        if (idPass) {
            shader.setUniform4("aColor", idToColor(id));
        } else {
            shader.setUniform4("aColor", item.color);
            shader.setUniform1("selected", id == frame.selectedId ? 1.0f : 0.0f);
        }
        item.primitive->draw();
    }
    shader.deactivateProgram();
}

void SceneRenderer::render(const Frame& frame) {
    if (!initialized_) return;

    prepareState();
    glViewport(0, 0, frame.size.width(), frame.size.height());
    glClearColor(settings_.background.x, settings_.background.y, settings_.background.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    drawGrid(frame);
    drawItems(frame, false);

    // маркер источника света
    flatShader_->activateProgram();
    setFrameUniforms(*flatShader_, frame);
    QMatrix4x4 model;
    model.translate(toQ(settings_.lightPosition));
    const float spin = static_cast<float>(std::fmod(0.5 * frame.animationFrames, 360.0));
    model.rotate(spin, 1.0f, 0.0f, 0.0f);
    model.rotate(spin, 0.0f, 1.0f, 0.0f);
    model.rotate(spin, 0.0f, 0.0f, 1.0f);
    flatShader_->setUniformMatrix4("model", model);
    flatShader_->setUniformMatrix3("normalMatrix", model.normalMatrix());
    flatShader_->setUniform4("aColor", toQ(settings_.lightColor));
    lightMarker_->draw();
    flatShader_->deactivateProgram();
}

int SceneRenderer::pick(const Frame& frame, int x, int y) {
    if (!initialized_ || frame.size.isEmpty()) return 0;
    if (x < 0 || y < 0 || x >= frame.size.width() || y >= frame.size.height()) return 0;

    if (!idFbo_ || idFbo_->size() != frame.size) {
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        idFbo_ = std::make_unique<QOpenGLFramebufferObject>(frame.size, format);
    }
    if (!idFbo_->isValid() || !idFbo_->bind()) return 0;

    prepareState();
    glDisable(GL_DITHER);
    glViewport(0, 0, frame.size.width(), frame.size.height());
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawItems(frame, true);

    unsigned char pixel[4] = {0, 0, 0, 0};
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(x, frame.size.height() - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);

    idFbo_->release();
    glEnable(GL_DITHER);

    const int id = pixel[0] | (pixel[1] << 8) | (pixel[2] << 16);
    return items_.count(id) ? id : 0;
}
