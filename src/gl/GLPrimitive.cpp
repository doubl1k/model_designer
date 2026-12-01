#include "GLPrimitive.h"


void GLPrimitive::configureAttributes() {
    vao_->attribPointer(0, 3, 6 * sizeof(float), 0);
    vao_->attribPointer(1, 3, 6 * sizeof(float), 3 * sizeof(float));
}

void GLPrimitive::load() {
    vao_ = std::make_unique<ArrayObject>();

    vao_->activate();

    if (!vbo) {
        vbo = std::make_shared<BufferObject>(BufferType::ArrayBuffer);
        vbo->setData(generateVertices(), BufferHint::StaticDraw);
    }
    if (!ebo) {
        ebo = std::make_shared<BufferObject>(BufferType::ElementBuffer);
        ebo->setData(generateIndices(), BufferHint::StaticDraw);
    }

    vbo->activate();
    configureAttributes();
    vao_->attachBuffer(vbo);
    vao_->attachBuffer(ebo);

    vao_->deactivate();
    vbo->deactivate();
}

void GLPrimitive::draw() {
    vao_->activate();
    glDrawElements(GL_TRIANGLES, indexCount(), GL_UNSIGNED_INT, nullptr);
    vao_->deactivate();
}
