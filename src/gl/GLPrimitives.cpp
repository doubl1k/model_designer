#include "GLPrimitives.h"

#include "core/Geometry.h"

// Cube
std::vector<float> GLCube::generateVertices() const { return geom::cube::generateVerticesNormal(side); }

std::vector<std::uint32_t> GLCube::generateIndices() const {
    std::vector<std::uint32_t> indices(36);
    for (std::uint32_t i = 0; i < 36; i++) indices[i] = i;
    return indices;
}

// Cylinder
std::vector<float> GLCylinder::generateVertices() const {
    return geom::cylinder::generateVerticesNormal(R, H, segments);
}
std::vector<std::uint32_t> GLCylinder::generateIndices() const { return geom::cylinder::generateIndices(segments); }

// Sphere
std::vector<float> GLSphere::generateVertices() const {
    return geom::sphere::generateVerticesNormal(R, slices, stacks);
}
std::vector<std::uint32_t> GLSphere::generateIndices() const { return geom::sphere::generateIndices(slices, stacks); }

// Torus
std::vector<float> GLTorus::generateVertices() const {
    return geom::torus::generateVerticesNormal(R, r, segments, sides);
}
std::vector<std::uint32_t> GLTorus::generateIndices() const { return geom::torus::generateIndices(segments, sides); }

// Star
GLStar2D::GLStar2D(float outerRadius, float innerRadius, int points, float thickness)
    : outerRadius(outerRadius),
      innerRadius(innerRadius),
      points(points),
      thickness(thickness),
      totalIndices_(static_cast<int>(geom::star::generateIndices(points).size())) {}

std::vector<float> GLStar2D::generateVertices() const {
    return geom::star::generateVerticesNormal(outerRadius, innerRadius, points, thickness);
}
std::vector<std::uint32_t> GLStar2D::generateIndices() const { return geom::star::generateIndices(points); }
