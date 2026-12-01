#pragma once

#include <stdexcept>
#include <vector>

#include "GLObject.h"

enum class BufferType : GLenum {
    ArrayBuffer = GL_ARRAY_BUFFER,
    ElementBuffer = GL_ELEMENT_ARRAY_BUFFER
};

enum class BufferHint : GLenum { StaticDraw = GL_STATIC_DRAW };

class BufferObject : public GLObject {
public:
    explicit BufferObject(BufferType type);
    ~BufferObject() override;

    GLuint id() const { return id_; }

    template <typename T>
    void setData(const std::vector<T>& data, BufferHint hint = BufferHint::StaticDraw) {
        if (data.empty()) throw std::invalid_argument("Массив должен содержать хотя бы один элемент");

        activate();
        glBufferData(static_cast<GLenum>(type_), static_cast<GLsizeiptr>(data.size() * sizeof(T)),
                     data.data(), static_cast<GLenum>(hint));
    }

    void activate();
    void deactivate();

private:
    BufferType type_;
    GLuint id_ = 0;
};
