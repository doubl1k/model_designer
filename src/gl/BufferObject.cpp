#include "BufferObject.h"

#include <QOpenGLContext>

BufferObject::BufferObject(BufferType type) : type_(type) { glGenBuffers(1, &id_); }

BufferObject::~BufferObject() {
    if (id_ != 0 && QOpenGLContext::currentContext()) glDeleteBuffers(1, &id_);
}

void BufferObject::activate() { glBindBuffer(static_cast<GLenum>(type_), id_); }

void BufferObject::deactivate() { glBindBuffer(static_cast<GLenum>(type_), 0); }
