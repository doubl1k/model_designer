#include "Requests.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace {
int nextRequestId() {
    static int next = 1;
    return next++;
}

Message::Resolver& nameResolver() {
    static Message::Resolver resolver;
    return resolver;
}

// Имя по умолчанию сохраняется в файле, поэтому переводится сразу при создании
std::string defaultName(const char* typeKey, int index) {
    const Message::Resolver& resolve = nameResolver();
    return (resolve ? resolve(typeKey) : std::string(typeKey)) + " #" + std::to_string(index);
}
}  // namespace

void setDefaultNameResolver(Message::Resolver resolver) { nameResolver() = std::move(resolver); }

Request::Request(std::optional<Vec3> coordinates, std::optional<Vec3> rotation,
                 std::optional<Vec3> rotationSpeed, std::optional<Vec4> color, std::string name)
    : name(std::move(name)), id_(nextRequestId()) {
    if (coordinates) this->coordinates = *coordinates;
    if (rotation) this->rotation = *rotation;
    if (rotationSpeed) this->rotationSpeed = *rotationSpeed;
    if (color) this->color = *color;
}

CubeRequest::CubeRequest(std::optional<float> side, std::optional<Vec3> coordinates,
                         std::optional<Vec3> rotation, std::optional<Vec3> rotationSpeed,
                         std::optional<Vec4> color)
    : Request(coordinates, rotation, rotationSpeed, color, defaultName("shape.cube", ++count_)) {
    if (side) this->side = *side;
}

CylinderRequest::CylinderRequest(std::optional<float> r, std::optional<float> h,
                                 std::optional<int> segments, std::optional<Vec3> coordinates,
                                 std::optional<Vec3> rotation, std::optional<Vec3> rotationSpeed,
                                 std::optional<Vec4> color)
    : Request(coordinates, rotation, rotationSpeed, color, defaultName("shape.cylinder", ++count_)) {
    if (r) R = *r;
    if (h) H = *h;
    if (segments) this->segments = *segments;
}

SphereRequest::SphereRequest(std::optional<float> r, std::optional<int> slices,
                             std::optional<int> stacks, std::optional<Vec3> coordinates,
                             std::optional<Vec3> rotation, std::optional<Vec3> rotationSpeed,
                             std::optional<Vec4> color)
    : Request(coordinates, rotation, rotationSpeed, color, defaultName("shape.sphere", ++count_)) {
    if (r) R = *r;
    if (slices) this->slices = *slices;
    if (stacks) this->stacks = *stacks;
}

TorusRequest::TorusRequest(std::optional<float> bigR, std::optional<float> smallR,
                           std::optional<int> segments, std::optional<int> sides,
                           std::optional<Vec3> coordinates, std::optional<Vec3> rotation,
                           std::optional<Vec3> rotationSpeed, std::optional<Vec4> color)
    : Request(coordinates, rotation, rotationSpeed, color, defaultName("shape.torus", ++count_)) {
    if (bigR) R = *bigR;
    if (smallR) r = *smallR;
    if (segments) this->segments = *segments;
    if (sides) this->sides = *sides;
}

Star2DRequest::Star2DRequest(std::optional<float> outerRadius, std::optional<float> innerRadius,
                             std::optional<float> thickness, std::optional<int> points,
                             std::optional<Vec3> coordinates, std::optional<Vec3> rotation,
                             std::optional<Vec3> rotationSpeed, std::optional<Vec4> color)
    : Request(coordinates, rotation, rotationSpeed, color, defaultName("shape.star2d", ++count_)) {
    if (outerRadius) this->outerRadius = *outerRadius;
    if (innerRadius) this->innerRadius = *innerRadius;
    if (thickness) this->thickness = *thickness;
    if (points) this->points = *points;
}

namespace {

PropertyDesc desc(const char* key, PropKind kind, const char* group, float min, float max, float step) {
    PropertyDesc d;
    d.key = key;
    d.kind = kind;
    d.group = group;
    d.min = min;
    d.max = max;
    d.step = step;
    return d;
}

PropertyDesc shapeFloat(const char* key, float min = 0.01f, float max = 1000.0f) {
    return desc(key, PropKind::Float, "shape", min, max, 0.1f);
}
PropertyDesc shapeInt(const char* key, int min, int max) {
    return desc(key, PropKind::Int, "shape", static_cast<float>(min), static_cast<float>(max), 1.0f);
}

const std::vector<PropertyDesc>& commonProperties() {
    static const std::vector<PropertyDesc> props = {
        desc("name", PropKind::Text, "common", 0, 0, 0),
        desc("position", PropKind::Vec3, "common", -1.0e6f, 1.0e6f, 0.1f),
        desc("rotation", PropKind::Vec3, "common", -1.0e6f, 1.0e6f, 1.0f),
        desc("rotationSpeed", PropKind::Vec3, "common", -1000.0f, 1000.0f, 0.1f),
        desc("scale", PropKind::Vec3, "common", 0.01f, 1000.0f, 0.1f),
        desc("color", PropKind::Color, "common", 0.0f, 1.0f, 0.05f),
    };
    return props;
}

float clampf(float v, float lo, float hi) { return std::min(std::max(v, lo), hi); }

bool finite(const PropValue& v) {
    for (float f : v.n)
        if (!std::isfinite(f)) return false;
    return true;
}

void clampValue(PropValue& v, const PropertyDesc& d) {
    switch (d.kind) {
        case PropKind::Bool:
            v.n[0] = v.n[0] > 0.5f ? 1.0f : 0.0f;
            break;
        case PropKind::Float:
            v.n[0] = clampf(v.n[0], d.min, d.max);
            break;
        case PropKind::Int:
            v.n[0] = clampf(std::round(v.n[0]), d.min, d.max);
            break;
        case PropKind::Vec3:
            for (int i = 0; i < 3; ++i) v.n[i] = clampf(v.n[i], d.min, d.max);
            v.n[3] = 0;
            break;
        case PropKind::Color:
            for (int i = 0; i < 4; ++i) v.n[i] = clampf(v.n[i], d.min, d.max);
            break;
        case PropKind::Text:
            break;
    }
}

}  // namespace

bool sanitizeValue(PropValue& value, const PropertyDesc& desc) {
    if (desc.kind != PropKind::Text && !finite(value)) return false;
    clampValue(value, desc);
    return true;
}

std::vector<PropertyDesc> Request::properties() const {
    std::vector<PropertyDesc> all = commonProperties();
    for (auto& d : shapeProperties()) all.push_back(std::move(d));
    return all;
}

std::optional<PropertyDesc> Request::findProperty(const std::string& key) const {
    for (const auto& d : properties())
        if (d.key == key) return d;
    return std::nullopt;
}

bool Request::getProperty(const std::string& key, PropValue& out) const {
    if (key == "name") out = PropValue::text(name);
    else if (key == "position") out = PropValue::vec3(coordinates);
    else if (key == "rotation") out = PropValue::vec3(rotation);
    else if (key == "rotationSpeed") out = PropValue::vec3(rotationSpeed);
    else if (key == "scale") out = PropValue::vec3(scale);
    else if (key == "color") out = PropValue::color(color);
    else return getShapeProperty(key, out);
    return true;
}

bool Request::setProperty(const std::string& key, const PropValue& value) {
    const auto found = findProperty(key);
    if (!found) return false;
    const PropertyDesc& d = *found;
    PropValue v = value;
    if (!sanitizeValue(v, d)) return false;

    PropValue current;
    getProperty(key, current);
    if (current == v) return true;

    if (key == "name") name = v.s;
    else if (key == "position") coordinates = v.asVec3();
    else if (key == "rotation") rotation = v.asVec3();
    else if (key == "rotationSpeed") rotationSpeed = v.asVec3();
    else if (key == "scale") scale = v.asVec3();
    else if (key == "color") color = v.asVec4();
    else setShapeProperty(key, v);
    touch();
    return true;
}

std::string Request::geometryKey() const {
    std::string key = typeName();
    for (const auto& d : shapeProperties()) {
        PropValue v;
        getShapeProperty(d.key, v);
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v.n[0], sizeof bits);
        key += ":" + std::to_string(bits);
    }
    return key;
}

// Cube
std::vector<PropertyDesc> CubeRequest::shapeProperties() const { return {shapeFloat("side")}; }
bool CubeRequest::getShapeProperty(const std::string& key, PropValue& out) const {
    if (key == "side") out = PropValue::scalar(side);
    else return false;
    return true;
}
void CubeRequest::setShapeProperty(const std::string& key, const PropValue& v) {
    if (key == "side") side = v.n[0];
}

// Cylinder
std::vector<PropertyDesc> CylinderRequest::shapeProperties() const {
    return {shapeFloat("radius"), shapeFloat("height"), shapeInt("segments", 3, 256)};
}
bool CylinderRequest::getShapeProperty(const std::string& key, PropValue& out) const {
    if (key == "radius") out = PropValue::scalar(R);
    else if (key == "height") out = PropValue::scalar(H);
    else if (key == "segments") out = PropValue::scalar(static_cast<float>(segments));
    else return false;
    return true;
}
void CylinderRequest::setShapeProperty(const std::string& key, const PropValue& v) {
    if (key == "radius") R = v.n[0];
    else if (key == "height") H = v.n[0];
    else if (key == "segments") segments = static_cast<int>(v.n[0]);
}

// Sphere
std::vector<PropertyDesc> SphereRequest::shapeProperties() const {
    return {shapeFloat("radius"), shapeInt("slices", 3, 256), shapeInt("stacks", 2, 256)};
}
bool SphereRequest::getShapeProperty(const std::string& key, PropValue& out) const {
    if (key == "radius") out = PropValue::scalar(R);
    else if (key == "slices") out = PropValue::scalar(static_cast<float>(slices));
    else if (key == "stacks") out = PropValue::scalar(static_cast<float>(stacks));
    else return false;
    return true;
}
void SphereRequest::setShapeProperty(const std::string& key, const PropValue& v) {
    if (key == "radius") R = v.n[0];
    else if (key == "slices") slices = static_cast<int>(v.n[0]);
    else if (key == "stacks") stacks = static_cast<int>(v.n[0]);
}

// Torus
std::vector<PropertyDesc> TorusRequest::shapeProperties() const {
    return {shapeFloat("majorRadius"), shapeFloat("minorRadius"), shapeInt("segments", 3, 256),
            shapeInt("sides", 3, 256)};
}
bool TorusRequest::getShapeProperty(const std::string& key, PropValue& out) const {
    if (key == "majorRadius") out = PropValue::scalar(R);
    else if (key == "minorRadius") out = PropValue::scalar(r);
    else if (key == "segments") out = PropValue::scalar(static_cast<float>(segments));
    else if (key == "sides") out = PropValue::scalar(static_cast<float>(sides));
    else return false;
    return true;
}
void TorusRequest::setShapeProperty(const std::string& key, const PropValue& v) {
    if (key == "majorRadius") R = v.n[0];
    else if (key == "minorRadius") r = v.n[0];
    else if (key == "segments") segments = static_cast<int>(v.n[0]);
    else if (key == "sides") sides = static_cast<int>(v.n[0]);
}

// Star
std::vector<PropertyDesc> Star2DRequest::shapeProperties() const {
    return {shapeInt("points", 2, 128), shapeFloat("outerRadius"), shapeFloat("innerRadius"),
            shapeFloat("thickness")};
}
bool Star2DRequest::getShapeProperty(const std::string& key, PropValue& out) const {
    if (key == "points") out = PropValue::scalar(static_cast<float>(points));
    else if (key == "outerRadius") out = PropValue::scalar(outerRadius);
    else if (key == "innerRadius") out = PropValue::scalar(innerRadius);
    else if (key == "thickness") out = PropValue::scalar(thickness);
    else return false;
    return true;
}
void Star2DRequest::setShapeProperty(const std::string& key, const PropValue& v) {
    if (key == "points") points = static_cast<int>(v.n[0]);
    else if (key == "outerRadius") outerRadius = v.n[0];
    else if (key == "innerRadius") innerRadius = v.n[0];
    else if (key == "thickness") thickness = v.n[0];
}

RequestPtr makeDefaultRequest(RequestType type) {
    const Vec4 gray{0.8f, 0.8f, 0.8f, 1.0f};
    switch (type) {
        case RequestType::Cube:
            return std::make_shared<CubeRequest>(std::nullopt, std::nullopt, std::nullopt, std::nullopt, gray);
        case RequestType::Sphere:
            return std::make_shared<SphereRequest>(std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                                                   std::nullopt, std::nullopt, gray);
        case RequestType::Cylinder:
            return std::make_shared<CylinderRequest>(std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                                                     std::nullopt, std::nullopt, gray);
        case RequestType::Torus:
            return std::make_shared<TorusRequest>(std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                                                  std::nullopt, std::nullopt, std::nullopt, gray);
        case RequestType::Star2D:
            return std::make_shared<Star2DRequest>(std::nullopt, std::nullopt, std::nullopt, std::nullopt,
                                                   std::nullopt, std::nullopt, std::nullopt, gray);
    }
    return nullptr;
}

const char* requestTypeKey(RequestType type) {
    switch (type) {
        case RequestType::Cube: return "shape.cube";
        case RequestType::Sphere: return "shape.sphere";
        case RequestType::Cylinder: return "shape.cylinder";
        case RequestType::Torus: return "shape.torus";
        case RequestType::Star2D: return "shape.star2d";
    }
    return "";
}

const std::vector<RequestType>& allRequestTypes() {
    static const std::vector<RequestType> types = {RequestType::Cube, RequestType::Sphere, RequestType::Cylinder,
                                                   RequestType::Torus, RequestType::Star2D};
    return types;
}

bool requestTypeFromName(const std::string& typeName, RequestType& out) {
    static const std::pair<const char*, RequestType> names[] = {
        {"CubeRequest", RequestType::Cube},         {"SphereRequest", RequestType::Sphere},
        {"CylinderRequest", RequestType::Cylinder}, {"TorusRequest", RequestType::Torus},
        {"Star2DRequest", RequestType::Star2D}};
    for (const auto& entry : names) {
        if (typeName == entry.first) {
            out = entry.second;
            return true;
        }
    }
    return false;
}
