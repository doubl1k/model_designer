#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "ArrayObject.h"
#include "BufferObject.h"
#include "GLObject.h"

class GLPrimitive : public GLObject {
public:
    GLPrimitive() = default;
    ~GLPrimitive() override = default;

    std::shared_ptr<BufferObject> vbo;
    std::shared_ptr<BufferObject> ebo;

    void load();
    void draw();

protected:
    virtual std::vector<float> generateVertices() const = 0;
    virtual std::vector<std::uint32_t> generateIndices() const = 0;
    virtual int indexCount() const = 0;
    virtual void configureAttributes();

private:
    std::unique_ptr<ArrayObject> vao_;
};
