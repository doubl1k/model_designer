#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "BufferObject.h"
#include "GLObject.h"

class ArrayObject : public GLObject {
public:
    ArrayObject();
    ~ArrayObject() override;

    void activate();
    void deactivate();

    void attachBuffer(const std::shared_ptr<BufferObject>& buffer);
    void attribPointer(GLuint index, int elementsPerVertex, int strideBytes, std::size_t offsetBytes);

    void draw(int start, int count);
    void drawElements(std::size_t startBytes, int count);
    void disableAttribAll();

private:
    GLuint id_ = 0;
    std::vector<GLuint> attribs_;
    std::vector<std::shared_ptr<BufferObject>> buffers_;
};
