#pragma once

#include "GLPrimitive.h"

class GLCube : public GLPrimitive {
public:
    explicit GLCube(float side) : side(side) {}

    float side;


protected:
    std::vector<float> generateVertices() const override;
    std::vector<std::uint32_t> generateIndices() const override;
    int indexCount() const override { return 6 * 6; }
};

class GLCylinder : public GLPrimitive {
public:
    GLCylinder(float r = 0.6f, float h = 1.0f, int segments = 32) : R(r), H(h), segments(segments) {}

    float R;
    float H;
    int segments;


protected:
    std::vector<float> generateVertices() const override;
    std::vector<std::uint32_t> generateIndices() const override;
    int indexCount() const override { return segments * 12; }
};

class GLSphere : public GLPrimitive {
public:
    GLSphere(float r = 1.3f, int slices = 32, int stacks = 32) : R(r), slices(slices), stacks(stacks) {}

    float R;
    int slices;
    int stacks;


protected:
    std::vector<float> generateVertices() const override;
    std::vector<std::uint32_t> generateIndices() const override;
    int indexCount() const override { return slices * stacks * 6; }
};

class GLTorus : public GLPrimitive {
public:
    GLTorus(float bigR = 2.0f, float smallR = 1.0f, int segments = 32, int sides = 32)
        : R(bigR), r(smallR), segments(segments), sides(sides) {}

    float R;
    float r;
    int segments;
    int sides;


protected:
    std::vector<float> generateVertices() const override;
    std::vector<std::uint32_t> generateIndices() const override;
    int indexCount() const override { return segments * sides * 6; }
};

class GLStar2D : public GLPrimitive {
public:
    GLStar2D(float outerRadius = 1.0f, float innerRadius = 0.4f, int points = 5,
             float thickness = 0.3f);

    float outerRadius;
    float innerRadius;
    int points;
    float thickness;


protected:
    std::vector<float> generateVertices() const override;
    std::vector<std::uint32_t> generateIndices() const override;
    int indexCount() const override { return totalIndices_; }

private:
    int totalIndices_;
};
