#pragma once

#include "Config.h"
#include "VecMath.h"

struct Ray {
    Vec3 origin;
    Vec3 dir;
};

class OrbitCamera {
public:
    Vec3 target{0.0f, 0.0f, 0.0f};
    float distance = 40.0f;
    float yawDeg = 0.0f;
    float pitchDeg = 12.0f;
    float fovYDeg = 45.0f;
    float nearPlane = 0.1f;
    float farPlane = 3000.0f;

    static constexpr float kMinDistance = 0.5f;
    static constexpr float kMaxDistance = 1500.0f;
    static constexpr float kOrbitDegPerPixel = 0.3f;
    static constexpr float kZoomFactor = 0.9f;

    float minDistance = kMinDistance;
    float maxDistance = kMaxDistance;
    float orbitDegPerPixel = kOrbitDegPerPixel;
    float zoomFactor = kZoomFactor;

    void applyConfig(const config::CameraConfig& c);

    Vec3 position() const;
    Vec3 forward() const;
    Vec3 right() const;
    Vec3 up() const;

    void orbit(float dxPixels, float dyPixels);
    void pan(float dxPixels, float dyPixels, float viewportHeightPixels);
    void zoom(float steps);

    void reset();
    void frame(const Vec3& center, float radius);

    Ray screenRay(float x, float y, float w, float h) const;
};

bool intersectRayPlane(const Ray& ray, const Vec3& planePoint, const Vec3& planeNormal, Vec3& hit);

bool closestParamOnLine(const Ray& ray, const Vec3& lineOrigin, const Vec3& lineDir, float& t);
