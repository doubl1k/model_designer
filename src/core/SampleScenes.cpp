#include "SampleScenes.h"

#include <cmath>

namespace {
constexpr float kPiF = 3.14159265358979323846f;
}

std::vector<RequestPtr> generatePerformanceTest() {
    std::vector<RequestPtr> list;
    list.reserve(1900);

    const float sphereRadius = 15.0f;
    const float goldenRatio = (1.0f + std::sqrt(5.0f)) / 2.0f;

    {
        const int cubesCount = 300;
        for (int i = 0; i < cubesCount; i++) {
            const float phi = 2.0f * kPiF * i / goldenRatio;
            const float theta = std::acos(1.0f - 2.0f * (i + 0.5f) / cubesCount);

            const float x = sphereRadius * std::sin(theta) * std::cos(phi);
            const float y = sphereRadius * std::cos(theta);
            const float z = sphereRadius * std::sin(theta) * std::sin(phi);

            const float r = 0.3f + 0.7f * static_cast<float>(i) / cubesCount;
            const float g = 0.2f + 0.5f * std::sin(i * 0.3f);
            const float b = 0.5f + 0.5f * std::cos(i * 0.2f);

            list.push_back(std::make_shared<CubeRequest>(
                0.8f, Vec3{x, y, z}, Vec3{0.0f, 0.0f, 0.0f},
                Vec3{0.1f + static_cast<float>(i) / cubesCount * 0.3f,
                     0.2f + static_cast<float>(i) / cubesCount * 0.5f,
                     0.15f + static_cast<float>(i) / cubesCount * 0.4f},
                Vec4{r, g, b, 1.0f}));
        }
    }

    {
        const float bigR = 1.2f;
        const float smallR = 0.7f;
        const int segments = 32;
        const int sides = 32;
        const int torusCount = 300;

        for (int i = 0; i < torusCount; i++) {
            const float phi = 2.0f * kPiF * i / goldenRatio;
            const float theta = std::acos(1.0f - 2.0f * (i + 0.5f) / torusCount);

            const float x = sphereRadius * std::sin(theta) * std::cos(phi);
            const float y = sphereRadius * std::cos(theta);
            const float z = sphereRadius * std::sin(theta) * std::sin(phi);

            const float r = 0.3f + 0.7f * static_cast<float>(i) / torusCount;
            const float g = 0.2f + 0.5f * std::sin(i * 0.3f);
            const float b = 0.5f + 0.5f * std::cos(i * 0.2f);

            list.push_back(std::make_shared<TorusRequest>(
                bigR, smallR, segments, sides, Vec3{x, y, z}, Vec3{0.0f, 0.0f, 0.0f},
                Vec3{0.1f + static_cast<float>(i) / torusCount * 0.3f,
                     0.2f + static_cast<float>(i) / torusCount * 0.5f,
                     0.15f + static_cast<float>(i) / torusCount * 0.4f},
                Vec4{r, g, b, 1.0f}));
        }
    }

    {
        const int cubesPerAxis = 10;
        const float cubeSize = 1.0f;
        const float startX = -5.0f;
        const float startY = 0.0f;
        const float startZ = -5.0f;
        const float offsetX = -30.0f;
        const float offsetY = 5.0f;
        const float offsetZ = -30.0f;

        for (int i = 0; i < cubesPerAxis; i++) {
            for (int j = 0; j < cubesPerAxis; j++) {
                for (int k = 0; k < cubesPerAxis; k++) {
                    const float x = startX + i * cubeSize;
                    const float y = startY + j * cubeSize;
                    const float z = startZ + k * cubeSize;

                    const float r = static_cast<float>(i) / (cubesPerAxis - 1);
                    const float g = static_cast<float>(j) / (cubesPerAxis - 1);
                    const float bVal = static_cast<float>(k) / (cubesPerAxis - 1);

                    list.push_back(std::make_shared<CubeRequest>(
                        cubeSize * 0.9f, Vec3{x + offsetX, y + offsetY, z + offsetZ},
                        Vec3{0.0f, 0.0f, 0.0f}, Vec3{0.0f, 0.5f, 0.3f}, Vec4{r, g, bVal, 1.0f}));
                }
            }
        }
    }

    {
        const int spheresCount = 300;
        const float spheresRadius = 0.8f;
        const int slices = 32;
        const int stacks = 32;
        const float xOffset = 40.0f;
        const float yOffset = 0.0f;
        const float zOffset = 15.0f;

        for (int i = 0; i < spheresCount; i++) {
            const float phi = 2.0f * kPiF * i / goldenRatio;
            const float theta = std::acos(1.0f - 2.0f * (i + 0.5f) / spheresCount);

            const float x = sphereRadius * std::sin(theta) * std::cos(phi) + xOffset;
            const float y = sphereRadius * std::cos(theta) + yOffset;
            const float z = sphereRadius * std::sin(theta) * std::sin(phi) + zOffset;

            const float r = 0.3f + 0.7f * static_cast<float>(i) / spheresCount;
            const float g = 0.2f + 0.5f * std::sin(i * 0.3f);
            const float b = 0.5f + 0.5f * std::cos(i * 0.2f);

            list.push_back(std::make_shared<SphereRequest>(
                spheresRadius * 2, slices, stacks, Vec3{x, y, z}, Vec3{0.0f, 0.0f, 0.0f},
                Vec3{0.1f + static_cast<float>(i) / spheresCount * 0.3f,
                     0.2f + static_cast<float>(i) / spheresCount * 0.5f,
                     0.15f + static_cast<float>(i) / spheresCount * 0.4f},
                Vec4{r, g, b, 1.0f}));
        }
    }

    return list;
}
