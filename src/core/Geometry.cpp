#include "Geometry.h"

#include <cmath>

namespace geom {

namespace {

constexpr float kPiF = 3.14159265358979323846f;  // MathF.PI
constexpr double kPi = 3.14159265358979323846;   // Math.PI

inline void push(Vertices& v, float x, float y, float z, float nx, float ny, float nz) {
    v.push_back(x);
    v.push_back(y);
    v.push_back(z);
    v.push_back(nx);
    v.push_back(ny);
    v.push_back(nz);
}

}  // namespace

// ============================== Cube ==============================
namespace cube {

Vertices generateVerticesNormal(float side) {
    const float h = side / 2.0f;
    return {
        // задняя грань (-Z)
        -h, -h, -h, 0.f, 0.f, -1.f,
         h, -h, -h, 0.f, 0.f, -1.f,
         h,  h, -h, 0.f, 0.f, -1.f,
         h,  h, -h, 0.f, 0.f, -1.f,
        -h,  h, -h, 0.f, 0.f, -1.f,
        -h, -h, -h, 0.f, 0.f, -1.f,
        // передняя грань (+Z)
        -h, -h,  h, 0.f, 0.f, 1.f,
         h, -h,  h, 0.f, 0.f, 1.f,
         h,  h,  h, 0.f, 0.f, 1.f,
         h,  h,  h, 0.f, 0.f, 1.f,
        -h,  h,  h, 0.f, 0.f, 1.f,
        -h, -h,  h, 0.f, 0.f, 1.f,
        // левая грань (-X)
        -h,  h,  h, -1.f, 0.f, 0.f,
        -h,  h, -h, -1.f, 0.f, 0.f,
        -h, -h, -h, -1.f, 0.f, 0.f,
        -h, -h, -h, -1.f, 0.f, 0.f,
        -h, -h,  h, -1.f, 0.f, 0.f,
        -h,  h,  h, -1.f, 0.f, 0.f,
        // правая грань (+X)
         h,  h,  h, 1.f, 0.f, 0.f,
         h,  h, -h, 1.f, 0.f, 0.f,
         h, -h, -h, 1.f, 0.f, 0.f,
         h, -h, -h, 1.f, 0.f, 0.f,
         h, -h,  h, 1.f, 0.f, 0.f,
         h,  h,  h, 1.f, 0.f, 0.f,
        // нижняя грань (-Y)
        -h, -h, -h, 0.f, -1.f, 0.f,
         h, -h, -h, 0.f, -1.f, 0.f,
         h, -h,  h, 0.f, -1.f, 0.f,
         h, -h,  h, 0.f, -1.f, 0.f,
        -h, -h,  h, 0.f, -1.f, 0.f,
        -h, -h, -h, 0.f, -1.f, 0.f,
        // верхняя грань (+Y)
        -h,  h, -h, 0.f, 1.f, 0.f,
         h,  h, -h, 0.f, 1.f, 0.f,
         h,  h,  h, 0.f, 1.f, 0.f,
         h,  h,  h, 0.f, 1.f, 0.f,
        -h,  h,  h, 0.f, 1.f, 0.f,
        -h,  h, -h, 0.f, 1.f, 0.f,
    };
}

Vertices generateVertices8(float side) {
    Vertices points;
    const float halfSide = side / 2;
    float y = -halfSide;
    for (int i = 0; i < 2; ++i, y += side) {
        float x = -halfSide;
        float z = -halfSide;

        points.push_back(x);
        points.push_back(y);
        points.push_back(z);

        x += side;

        points.push_back(x);
        points.push_back(y);
        points.push_back(z);

        z += side;

        points.push_back(x);
        points.push_back(y);
        points.push_back(z);

        x -= side;

        points.push_back(x);
        points.push_back(y);
        points.push_back(z);
    }
    return points;
}

Indices generateIndices() {
    return {
        0, 1, 3, 1, 2, 3,
        4, 7, 5, 7, 6, 5,
        3, 2, 6, 3, 6, 7,
        2, 1, 5, 2, 5, 6,
        1, 0, 5, 0, 4, 5,
        0, 3, 4, 3, 7, 4,
    };
}

}  // namespace cube

// ============================ Cylinder ============================
namespace cylinder {

Vertices generateVerticesNormal(float r, float h, int segments) {
    Vertices vertices;

    const float halfH = h / 2.0f;
    const double angleDelta = 2 * kPi / segments;

    // Нижнее основание
    const float yBottom = -halfH;
    push(vertices, 0, yBottom, 0, 0, -1, 0);

    double angle = 0;
    for (int j = 0; j < segments; ++j, angle += angleDelta) {
        const float x = static_cast<float>(r * std::cos(angle));
        const float z = static_cast<float>(r * std::sin(angle));
        push(vertices, x, yBottom, z, 0, -1, 0);
    }

    // Верхнее основание
    const float yTop = halfH;
    push(vertices, 0, yTop, 0, 0, 1, 0);

    angle = 0;
    for (int j = 0; j < segments; ++j, angle += angleDelta) {
        const float x = static_cast<float>(r * std::cos(angle));
        const float z = static_cast<float>(r * std::sin(angle));
        push(vertices, x, yTop, z, 0, 1, 0);
    }

    // Боковая поверхность
    angle = 0;
    for (int j = 0; j < segments; ++j, angle += angleDelta) {
        const float x = static_cast<float>(r * std::cos(angle));
        const float z = static_cast<float>(r * std::sin(angle));
        const float nx = static_cast<float>(std::cos(angle));
        const float nz = static_cast<float>(std::sin(angle));

        push(vertices, x, yBottom, z, nx, 0, nz);  // нижняя вершина
        push(vertices, x, yTop, z, nx, 0, nz);     // верхняя вершина
    }

    return vertices;
}

Indices generateIndices(int segments) {
    Indices indices;

    const int vertsPerCap = segments + 1;

    // Основания
    for (int i = 0; i < 2; ++i) {
        const int center = i * vertsPerCap;

        for (int j = 1; j < segments; ++j) {
            indices.push_back(center + j);
            indices.push_back(center);
            indices.push_back(center + j + 1);
        }
        indices.push_back(center + segments);
        indices.push_back(center);
        indices.push_back(center + 1);
    }

    // Боковая поверхность
    const int sideStart = 2 * vertsPerCap;

    for (int j = 1; j <= segments; ++j) {
        const int next = j % segments + 1;

        const int bottomLeft = sideStart + (j - 1) * 2;
        const int topLeft = bottomLeft + 1;
        const int bottomRight = sideStart + (next - 1) * 2;
        const int topRight = bottomRight + 1;

        indices.push_back(bottomLeft);
        indices.push_back(topLeft);
        indices.push_back(bottomRight);

        indices.push_back(bottomRight);
        indices.push_back(topLeft);
        indices.push_back(topRight);
    }

    return indices;
}

}  // namespace cylinder

// ============================== Sphere ==============================
namespace sphere {

Vertices generateVerticesNormal(float radius, int slices, int stacks) {
    Vertices vertices;

    for (int i = 0; i <= stacks; i++) {
        const float theta = kPiF / 2.0f - i * kPiF / stacks;
        const float cosTheta = std::cos(theta);
        const float sinTheta = std::sin(theta);

        for (int j = 0; j <= slices; j++) {
            const float phi = j * 2.0f * kPiF / slices;
            const float cosPhi = std::cos(phi);
            const float sinPhi = std::sin(phi);

            const float x = radius * cosTheta * cosPhi;
            const float y = radius * sinTheta;
            const float z = radius * cosTheta * sinPhi;

            const float nx = cosTheta * cosPhi;
            const float ny = sinTheta;
            const float nz = cosTheta * sinPhi;

            push(vertices, x, y, z, nx, ny, nz);
        }
    }

    return vertices;
}

Indices generateIndices(int slices, int stacks) {
    Indices indices;

    for (int i = 0; i < stacks; i++) {
        for (int j = 0; j < slices; j++) {
            const int a = i * (slices + 1) + j;
            const int b = a + 1;
            const int c = (i + 1) * (slices + 1) + j;
            const int d = c + 1;

            indices.push_back(a);
            indices.push_back(c);
            indices.push_back(b);

            indices.push_back(b);
            indices.push_back(c);
            indices.push_back(d);
        }
    }

    return indices;
}

}  // namespace sphere

// ============================== Torus ==============================
namespace torus {

// Тор строится по математической модели: одна окружность (малая, радиус r)
// "катится" вдоль другой (большая, радиус R) и описывает точки поверхности.
Vertices generateVerticesNormal(float R, float r, int segments, int sides) {
    Vertices vertices;

    for (int i = 0; i <= sides; i++) {
        const float theta = i * 2.0f * kPiF / sides;
        const float cosTheta = std::cos(theta);
        const float sinTheta = std::sin(theta);

        for (int j = 0; j <= segments; j++) {
            const float phi = j * 2.0f * kPiF / segments;
            const float cosPhi = std::cos(phi);
            const float sinPhi = std::sin(phi);

            // Позиция вершины
            const float x = (R + r * cosTheta) * cosPhi;
            const float y = r * sinTheta;
            const float z = (R + r * cosTheta) * sinPhi;

            // Нормаль: от центра трубки к точке на поверхности
            const float nx = cosTheta * cosPhi;
            const float ny = sinTheta;
            const float nz = cosTheta * sinPhi;

            push(vertices, x, y, z, nx, ny, nz);
        }
    }

    return vertices;
}

Vertices generateVertices(float R, float r, int segments, int sides) {
    Vertices vertices;

    for (int i = 0; i <= sides; i++) {
        const float theta = i * 2.0f * kPiF / sides;
        const float cosTheta = std::cos(theta);
        const float sinTheta = std::sin(theta);

        for (int j = 0; j <= segments; j++) {
            const float phi = j * 2.0f * kPiF / segments;
            const float cosPhi = std::cos(phi);
            const float sinPhi = std::sin(phi);

            vertices.push_back((R + r * cosTheta) * cosPhi);
            vertices.push_back(r * sinTheta);
            vertices.push_back((R + r * cosTheta) * sinPhi);
        }
    }
    return vertices;
}

// Поверхность - прямоугольная сетка; каждый прямоугольник делится на 2 треугольника.
Indices generateIndices(int segments, int sides) {
    const int vertsPerRow = segments + 1;
    Indices indices;

    for (int i = 0; i < sides; i++) {
        for (int j = 0; j < segments; j++) {
            const int a = i * vertsPerRow + j;
            const int b = a + 1;
            const int c = (i + 1) * vertsPerRow + j;
            const int d = c + 1;

            indices.push_back(a);
            indices.push_back(c);
            indices.push_back(b);

            indices.push_back(b);
            indices.push_back(c);
            indices.push_back(d);
        }
    }
    return indices;
}

}  // namespace torus

// =============================== Star ===============================
namespace star {

Vertices generateVerticesNormal(float outerRadius, float innerRadius, int points, float thickness) {
    Vertices vertices;
    const float halfThickness = thickness / 2.0f;

    // Передняя грань: центр + вершины
    push(vertices, 0, 0, halfThickness, 0, 0, 1);

    for (int i = 0; i < points * 2; i++) {
        const float angle = i * kPiF / points - kPiF / 2;
        const float radius = (i % 2 == 0) ? outerRadius : innerRadius;
        push(vertices, radius * std::cos(angle), radius * std::sin(angle), halfThickness, 0, 0, 1);
    }

    // Задняя грань: центр + вершины
    push(vertices, 0, 0, -halfThickness, 0, 0, -1);

    for (int i = 0; i < points * 2; i++) {
        const float angle = i * kPiF / points - kPiF / 2;
        const float radius = (i % 2 == 0) ? outerRadius : innerRadius;
        push(vertices, radius * std::cos(angle), radius * std::sin(angle), -halfThickness, 0, 0, -1);
    }

    // Боковые грани: на каждую вершину контура - нижняя и верхняя точки
    for (int i = 0; i < points * 2; i++) {
        const float angle = i * kPiF / points - kPiF / 2;
        const float radius = (i % 2 == 0) ? outerRadius : innerRadius;
        const float x = radius * std::cos(angle);
        const float y = radius * std::sin(angle);

        const float nx = std::cos(angle);
        const float ny = std::sin(angle);

        push(vertices, x, y, -halfThickness, nx, ny, 0);  // нижняя
        push(vertices, x, y, halfThickness, nx, ny, 0);   // верхняя
    }

    return vertices;
}

Indices generateIndices(int points) {
    Indices indices;
    const int vertsPerFace = points * 2 + 1;  // центр + лучи

    // Передняя грань
    const int frontCenter = 0;
    for (int i = 1; i <= points * 2; i++) {
        const int next = (i % (points * 2)) + 1;
        indices.push_back(frontCenter);
        indices.push_back(frontCenter + i);
        indices.push_back(frontCenter + next);
    }

    // Задняя грань
    const int backCenter = vertsPerFace;
    for (int i = 1; i <= points * 2; i++) {
        const int next = (i % (points * 2)) + 1;
        indices.push_back(backCenter);
        indices.push_back(backCenter + next);
        indices.push_back(backCenter + i);
    }

    // Боковые грани
    const int sideStart = 2 * vertsPerFace;
    for (int i = 0; i < points * 2; i++) {
        const int next = (i + 1) % (points * 2);

        const int bottomLeft = sideStart + i * 2;
        const int topLeft = bottomLeft + 1;
        const int bottomRight = sideStart + next * 2;
        const int topRight = bottomRight + 1;

        indices.push_back(bottomLeft);
        indices.push_back(topLeft);
        indices.push_back(bottomRight);

        indices.push_back(bottomRight);
        indices.push_back(topLeft);
        indices.push_back(topRight);
    }

    return indices;
}

}  // namespace star

}  // namespace geom
