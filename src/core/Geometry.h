#pragma once

#include <cstdint>
#include <vector>

namespace geom {

using Vertices = std::vector<float>;
using Indices = std::vector<std::uint32_t>;

namespace cube {
Vertices generateVerticesNormal(float side = 1.0f);
Vertices generateVertices8(float side = 1.0f);
Indices generateIndices();
}  // namespace cube

namespace cylinder {
Vertices generateVerticesNormal(float r, float h, int segments);
Indices generateIndices(int segments);
}  // namespace cylinder

namespace sphere {
Vertices generateVerticesNormal(float radius, int slices, int stacks);
Indices generateIndices(int slices, int stacks);
}  // namespace sphere

namespace torus {
Vertices generateVerticesNormal(float R, float r, int segments, int sides);
Vertices generateVertices(float R, float r, int segments, int sides);
Indices generateIndices(int segments, int sides);
}  // namespace torus

namespace star {
Vertices generateVerticesNormal(float outerRadius = 1.0f, float innerRadius = 0.4f,
                                int points = 5, float thickness = 0.3f);
Indices generateIndices(int points = 5);
}  // namespace star

}  // namespace geom
