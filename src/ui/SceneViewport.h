#pragma once

#include <QPointF>
#include <QPointer>
#include <QQuickFramebufferObject>
#include <QtQml/qqmlregistration.h>

#include "SceneController.h"
#include "core/Camera.h"

class ViewportRenderer;

class SceneViewport : public QQuickFramebufferObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(SceneController* controller READ controller WRITE setController NOTIFY controllerChanged)

public:
    explicit SceneViewport(QQuickItem* parent = nullptr);

    Renderer* createRenderer() const override;

    SceneController* controller() const { return controller_; }
    void setController(SceneController* controller);

    Q_INVOKABLE void resetCamera();
    Q_INVOKABLE void focusSelected();

signals:
    void controllerChanged();

public slots:
    void handlePicked(int id, int serial);
    void handleRenderError(const QString& message);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private:
    friend class ViewportRenderer;

    void requestPick(const QPointF& pos);
    void applyConfig();
    void cameraChanged();
    void stopInteraction();
    int axisFromKey(const QKeyEvent* event) const;

    QPointer<SceneController> controller_;
    OrbitCamera camera_;
    float gridHalfSize_ = 0.0f;
    float gridStep_ = 0.0f;

    QPointF lastPos_;
    QPointF pressPos_;
    bool leftDown_ = false;
    bool orbiting_ = false;
    bool panning_ = false;
    bool dragging_ = false;
    int axisLock_ = 0;

    bool pickPending_ = false;
    QPointF pickPos_;
    int pickSerial_ = 0;
};
