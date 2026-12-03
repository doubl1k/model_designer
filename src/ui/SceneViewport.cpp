#include "SceneViewport.h"

#include <algorithm>
#include <exception>

#include <QKeyEvent>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QQuickOpenGLUtils>
#include <QWheelEvent>

#include "ConfigManager.h"
#include "SceneController.h"
#include "gl/SceneRenderer.h"

namespace {
QVector3D toQ(const Vec3& v) { return QVector3D(v.x, v.y, v.z); }
}  // namespace

class ViewportRenderer : public QQuickFramebufferObject::Renderer {
public:
    QOpenGLFramebufferObject* createFramebufferObject(const QSize& size) override {
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        format.setSamples(ConfigManager::instance()->startupMsaaSamples());
        return new QOpenGLFramebufferObject(size, format);
    }

    void synchronize(QQuickFramebufferObject* item) override {
        auto* viewport = static_cast<SceneViewport*>(item);
        item_ = viewport;
        camera_ = viewport->camera_;
        gridHalfSize_ = viewport->gridHalfSize_;
        gridStep_ = viewport->gridStep_;
        itemSize_ = QSizeF(viewport->width(), viewport->height());

        pickRequested_ = viewport->pickPending_;
        pickPos_ = viewport->pickPos_;
        pickSerial_ = viewport->pickSerial_;
        viewport->pickPending_ = false;

        EditorViewModel* vm = viewport->controller_ ? viewport->controller_->viewModel() : nullptr;
        if (vm) {
            selectedId_ = vm->selectedId();
            animationFrames_ = vm->animationFrames();
            if (renderer_.isInitialized()) {
                renderer_.sync(vm->scene());

                QQuickOpenGLUtils::resetOpenGLState();
            }
        }
    }

    void render() override {
        QOpenGLFramebufferObject* fbo = framebufferObject();

        if (!renderer_.isInitialized() && !initFailed_) {
            try {
                renderer_.initialize();
                if (item_) QMetaObject::invokeMethod(item_.data(), "update", Qt::QueuedConnection);
            } catch (const std::exception& e) {
                initFailed_ = true;
                if (item_)
                    QMetaObject::invokeMethod(item_.data(), "handleRenderError", Qt::QueuedConnection,
                                              Q_ARG(QString, QString::fromUtf8(e.what())));
            }
        }
        if (!renderer_.isInitialized()) return;

        SceneRenderer::Frame frame;
        frame.size = fbo->size();
        frame.view.lookAt(toQ(camera_.position()), toQ(camera_.target), QVector3D(0.0f, 1.0f, 0.0f));
        const float aspect = static_cast<float>(frame.size.width()) / static_cast<float>(std::max(1, frame.size.height()));
        frame.projection.perspective(camera_.fovYDeg, aspect, camera_.nearPlane, camera_.farPlane);
        frame.cameraPos = toQ(camera_.position());
        frame.animationFrames = animationFrames_;
        frame.gridHalfSize = gridHalfSize_;
        frame.gridStep = gridStep_;
        frame.selectedId = selectedId_;

        if (pickRequested_ && itemSize_.width() > 0 && itemSize_.height() > 0) {
            pickRequested_ = false;
            const int px = static_cast<int>(pickPos_.x() * frame.size.width() / itemSize_.width());
            const int py = static_cast<int>(pickPos_.y() * frame.size.height() / itemSize_.height());
            const int id = renderer_.pick(frame, px, py);
            fbo->bind();
            if (item_)
                QMetaObject::invokeMethod(item_.data(), "handlePicked", Qt::QueuedConnection, Q_ARG(int, id),
                                          Q_ARG(int, pickSerial_));
        }

        renderer_.render(frame);

        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    SceneRenderer renderer_;
    QPointer<SceneViewport> item_;
    OrbitCamera camera_;
    float gridHalfSize_ = 0.0f;
    float gridStep_ = 0.0f;
    QSizeF itemSize_;
    int selectedId_ = 0;
    double animationFrames_ = 0.0;
    bool pickRequested_ = false;
    QPointF pickPos_;
    int pickSerial_ = 0;
    bool initFailed_ = false;
};

SceneViewport::SceneViewport(QQuickItem* parent) : QQuickFramebufferObject(parent) {
    setAcceptedMouseButtons(Qt::AllButtons);
    setActiveFocusOnTab(true);
    setFlag(QQuickItem::ItemAcceptsInputMethod, false);

    applyConfig();
    connect(ConfigManager::instance(), &ConfigManager::configChanged, this, &SceneViewport::applyConfig);
}

void SceneViewport::applyConfig() {
    const auto cfg = ConfigManager::instance()->snapshot();
    camera_.applyConfig(cfg->camera);
    gridHalfSize_ = static_cast<float>(cfg->grid.halfSize);
    gridStep_ = static_cast<float>(cfg->grid.step);
    update();
}

QQuickFramebufferObject::Renderer* SceneViewport::createRenderer() const { return new ViewportRenderer; }

void SceneViewport::setController(SceneController* controller) {
    if (controller_.data() == controller) return;
    if (controller_) disconnect(controller_.data(), nullptr, this, nullptr);
    controller_ = controller;
    if (controller) {
        connect(controller, &SceneController::viewChanged, this, [this] { update(); });
        controller->setSpawnPoint(toQ(camera_.target));
    }
    emit controllerChanged();
    update();
}

void SceneViewport::cameraChanged() {
    if (controller_) controller_->setSpawnPoint(toQ(camera_.target));
    update();
}

void SceneViewport::resetCamera() {
    camera_.reset();
    cameraChanged();
}

void SceneViewport::focusSelected() {
    if (!controller_) return;
    const RequestPtr selected = controller_->viewModel()->selected();
    if (!selected) return;
    const Vec3 s = selected->scale;
    camera_.frame(selected->coordinates, 2.5f * std::max({s.x, s.y, s.z}));
    cameraChanged();
}

void SceneViewport::requestPick(const QPointF& pos) {
    pickPos_ = pos;
    pickPending_ = true;
    ++pickSerial_;
    update();
}

void SceneViewport::handlePicked(int id, int serial) {
    if (!controller_ || serial != pickSerial_) return;
    controller_->select(id);
    if (id != 0 && leftDown_) {
        EditorViewModel* vm = controller_->viewModel();
        const Ray ray = camera_.screenRay(static_cast<float>(pressPos_.x()), static_cast<float>(pressPos_.y()),
                                          static_cast<float>(width()), static_cast<float>(height()));
        dragging_ = vm->beginDrag(ray, camera_.forward());
    }
}

void SceneViewport::handleRenderError(const QString& message) {
    if (controller_) emit controller_->errorOccurred(tr("OpenGL error:\n") + message);
}

void SceneViewport::mousePressEvent(QMouseEvent* event) {
    forceActiveFocus(Qt::MouseFocusReason);
    lastPos_ = event->position();
    switch (event->button()) {
        case Qt::LeftButton:
            leftDown_ = true;
            pressPos_ = event->position();
            requestPick(event->position());
            break;
        case Qt::RightButton: orbiting_ = true; break;
        case Qt::MiddleButton: panning_ = true; break;
        default: event->ignore(); return;
    }
    event->accept();
}

void SceneViewport::mouseMoveEvent(QMouseEvent* event) {
    const QPointF pos = event->position();
    const QPointF delta = pos - lastPos_;
    lastPos_ = pos;

    if (orbiting_) {
        camera_.orbit(static_cast<float>(delta.x()), static_cast<float>(delta.y()));
        cameraChanged();
    }
    if (panning_) {
        camera_.pan(static_cast<float>(delta.x()), static_cast<float>(delta.y()), static_cast<float>(height()));
        cameraChanged();
    }
    if (dragging_ && controller_) {
        const Ray ray = camera_.screenRay(static_cast<float>(pos.x()), static_cast<float>(pos.y()),
                                          static_cast<float>(width()), static_cast<float>(height()));
        controller_->viewModel()->dragTo(ray, axisLock_);
    }
    event->accept();
}

void SceneViewport::mouseReleaseEvent(QMouseEvent* event) {
    switch (event->button()) {
        case Qt::LeftButton:
            leftDown_ = false;
            if (dragging_ && controller_) controller_->viewModel()->endDrag();
            dragging_ = false;
            break;
        case Qt::RightButton: orbiting_ = false; break;
        case Qt::MiddleButton: panning_ = false; break;
        default: break;
    }
    event->accept();
}

void SceneViewport::stopInteraction() {
    if (dragging_ && controller_) controller_->viewModel()->endDrag();
    dragging_ = false;
    leftDown_ = false;
    orbiting_ = false;
    panning_ = false;
    axisLock_ = 0;
}

void SceneViewport::mouseUngrabEvent() { stopInteraction(); }

void SceneViewport::wheelEvent(QWheelEvent* event) {
    camera_.zoom(static_cast<float>(event->angleDelta().y()) / 120.0f);
    cameraChanged();
    event->accept();
}

int SceneViewport::axisFromKey(const QKeyEvent* event) const {
    const QString t = event->text().toLower();
    if (t == QLatin1String("x") || t == QString::fromUtf8("ч")) return 1;
    if (t == QLatin1String("y") || t == QString::fromUtf8("н")) return 2;
    if (t == QLatin1String("z") || t == QString::fromUtf8("я")) return 3;
    return 0;
}

void SceneViewport::keyPressEvent(QKeyEvent* event) {
    if (event->isAutoRepeat()) {
        event->accept();
        return;
    }
    if (const int axis = axisFromKey(event)) {
        axisLock_ = axis;
        event->accept();
        return;
    }
    switch (event->key()) {
        case Qt::Key_Delete:
        case Qt::Key_Backspace:
            if (controller_) controller_->deleteSelected();
            break;
        case Qt::Key_Escape:
            if (dragging_ && controller_) {
                controller_->viewModel()->cancelDrag();
                dragging_ = false;
            }
            break;
        case Qt::Key_F: focusSelected(); break;
        default: event->ignore(); return;
    }
    event->accept();
}

void SceneViewport::keyReleaseEvent(QKeyEvent* event) {
    if (event->isAutoRepeat()) return;
    if (axisFromKey(event) != 0) {
        axisLock_ = 0;
        event->accept();
        return;
    }
    event->ignore();
}
