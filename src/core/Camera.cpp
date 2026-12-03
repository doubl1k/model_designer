#include "Camera.h"

#include <algorithm>

namespace {
constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
}  // namespace

Vec3 OrbitCamera::position() const {
    const float yaw = yawDeg * kDegToRad;
    const float pitch = pitchDeg * kDegToRad;
    const Vec3 dir{std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)};
    return target + dir * distance;
}

Vec3 OrbitCamera::forward() const { return normalized(target - position()); }

Vec3 OrbitCamera::right() const { return normalized(cross(forward(), Vec3{0.0f, 1.0f, 0.0f})); }

Vec3 OrbitCamera::up() const { return cross(right(), forward()); }

void OrbitCamera::orbit(float dxPixels, float dyPixels) {
    yawDeg -= dxPixels * orbitDegPerPixel;
    pitchDeg = std::clamp(pitchDeg + dyPixels * orbitDegPerPixel, -89.0f, 89.0f);

    while (yawDeg > 180.0f) yawDeg -= 360.0f;
    while (yawDeg <= -180.0f) yawDeg += 360.0f;
}

void OrbitCamera::pan(float dxPixels, float dyPixels, float viewportHeightPixels) {
    if (viewportHeightPixels < 1.0f) return;
    const float worldPerPixel = 2.0f * distance * std::tan(fovYDeg * kDegToRad * 0.5f) / viewportHeightPixels;
    target = target - right() * (dxPixels * worldPerPixel) + up() * (dyPixels * worldPerPixel);
}

void OrbitCamera::zoom(float steps) {
    distance = std::clamp(distance * std::pow(zoomFactor, steps), minDistance, maxDistance);
}

void OrbitCamera::applyConfig(const config::CameraConfig& c) {
    fovYDeg = static_cast<float>(c.fovYDeg);
    nearPlane = static_cast<float>(c.nearPlane);
    farPlane = static_cast<float>(c.farPlane);
    minDistance = static_cast<float>(c.minDistance);
    maxDistance = static_cast<float>(c.maxDistance);
    orbitDegPerPixel = static_cast<float>(c.orbitDegPerPixel);
    zoomFactor = static_cast<float>(c.zoomFactor);
    distance = std::clamp(distance, minDistance, maxDistance);
}

void OrbitCamera::reset() {
    target = {0.0f, 0.0f, 0.0f};
    distance = 40.0f;
    yawDeg = 0.0f;
    pitchDeg = 12.0f;
}

void OrbitCamera::frame(const Vec3& center, float radius) {
    target = center;
    const float r = std::max(radius, 0.5f);
    distance = std::clamp(r / std::sin(fovYDeg * kDegToRad * 0.5f) * 1.2f, minDistance, maxDistance);
}

Ray OrbitCamera::screenRay(float x, float y, float w, float h) const {
    const float width = std::max(w, 1.0f);
    const float height = std::max(h, 1.0f);
    const float tanHalf = std::tan(fovYDeg * kDegToRad * 0.5f);
    const float ndcX = 2.0f * x / width - 1.0f;
    const float ndcY = 1.0f - 2.0f * y / height;
    const Vec3 f = forward();
    const Vec3 r = right();
    const Vec3 u = cross(r, f);
    const Vec3 dir = normalized(f + r * (ndcX * tanHalf * width / height) + u * (ndcY * tanHalf));
    return {position(), dir};
}

bool intersectRayPlane(const Ray& ray, const Vec3& planePoint, const Vec3& planeNormal, Vec3& hit) {
    const float denom = dot(planeNormal, ray.dir);
    if (std::fabs(denom) < 1e-6f) return false;
    const float t = dot(planePoint - ray.origin, planeNormal) / denom;
    if (t < 0.0f) return false;
    hit = ray.origin + ray.dir * t;
    return true;
}

bool closestParamOnLine(const Ray& ray, const Vec3& lineOrigin, const Vec3& lineDir, float& t) {
    // Ближайшие точки двух прямых: P(s) = ray.origin + s*d1, Q(t) = lineOrigin + t*d2.
    const Vec3 d1 = ray.dir;
    const Vec3 d2 = lineDir;
    const Vec3 w0 = ray.origin - lineOrigin;
    const float a = dot(d1, d1);
    const float b = dot(d1, d2);
    const float c = dot(d2, d2);
    const float d = dot(d1, w0);
    const float e = dot(d2, w0);
    const float denom = a * c - b * b;
    if (std::fabs(denom) < 1e-8f) return false;
    t = (a * e - b * d) / denom;
    return true;
}
