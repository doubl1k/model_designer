#include "ArrayObject.h"

#include <QOpenGLContext>

ArrayObject::ArrayObject() { glGenVertexArrays(1, &id_); }

ArrayObject::~ArrayObject() {
    if (id_ != 0 && QOpenGLContext::currentContext()) glDeleteVertexArrays(1, &id_);
}

void ArrayObject::activate() { glBindVertexArray(id_); }

void ArrayObject::deactivate() { glBindVertexArray(0); }

void ArrayObject::attachBuffer(const std::shared_ptr<BufferObject>& buffer) {
    activate();
    buffer->activate();
    buffers_.push_back(buffer);
}

void ArrayObject::attribPointer(GLuint index, int elementsPerVertex, int strideBytes, std::size_t offsetBytes) {
    attribs_.push_back(index);
    glEnableVertexAttribArray(index);
    glVertexAttribPointer(index, elementsPerVertex, GL_FLOAT, GL_FALSE, strideBytes,
                          reinterpret_cast<const void*>(offsetBytes));
}

void ArrayObject::draw(int start, int count) {
    activate();
    glDrawArrays(GL_TRIANGLES, start, count);
}

void ArrayObject::drawElements(std::size_t startBytes, int count) {
    activate();
    glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, reinterpret_cast<const void*>(startBytes));
}

void ArrayObject::disableAttribAll() {
    for (GLuint attrib : attribs_) glDisableVertexAttribArray(attrib);
}
