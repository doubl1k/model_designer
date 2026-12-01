#pragma once

#include <QOpenGLExtraFunctions>

class GLObject : protected QOpenGLExtraFunctions {
public:
    GLObject() { initializeOpenGLFunctions(); }
    virtual ~GLObject() = default;

    GLObject(const GLObject&) = delete;
    GLObject& operator=(const GLObject&) = delete;
};
