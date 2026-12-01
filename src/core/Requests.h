#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Message.h"
#include "Vec.h"

enum class RequestType { Cube, Sphere, Cylinder, Torus, Star2D };

enum class PropKind { Float, Int, Vec3, Color, Text, Bool };

struct PropValue {
    std::array<float, 4> n{0, 0, 0, 0};
    std::string s;

    PropValue() = default;
    static PropValue scalar(float v) { PropValue p; p.n[0] = v; return p; }
    static PropValue vec3(const Vec3& v) { PropValue p; p.n = {v.x, v.y, v.z, 0}; return p; }
    static PropValue color(const Vec4& v) { PropValue p; p.n = {v.x, v.y, v.z, v.w}; return p; }
    static PropValue text(std::string t) { PropValue p; p.s = std::move(t); return p; }

    Vec3 asVec3() const { return {n[0], n[1], n[2]}; }
    Vec4 asVec4() const { return {n[0], n[1], n[2], n[3]}; }
    bool operator==(const PropValue& o) const { return n == o.n && s == o.s; }
    bool operator!=(const PropValue& o) const { return !(*this == o); }
};

struct PropertyDesc {
    std::string key;
    PropKind kind = PropKind::Float;
    std::string group;  // "common" | "shape" | "scene"
    float min = -1.0e6f;
    float max = 1.0e6f;
    float step = 0.1f;
};

inline std::string propertyLabelKey(const std::string& key) { return "property." + key; }

bool sanitizeValue(PropValue& value, const PropertyDesc& desc);

class Request {
public:
    virtual ~Request() = default;

    virtual RequestType type() const = 0;
    virtual const char* typeName() const = 0;

    int id() const { return id_; }

    unsigned version() const { return version_; }
    void touch() { ++version_; }

    std::string name;
    Vec3 coordinates;
    Vec3 rotation;
    Vec3 rotationSpeed;
    Vec3 scale{1.0f, 1.0f, 1.0f};
    Vec4 color{1.0f, 1.0f, 1.0f, 1.0f};

    std::vector<PropertyDesc> properties() const;
    virtual std::vector<PropertyDesc> shapeProperties() const = 0;

    std::optional<PropertyDesc> findProperty(const std::string& key) const;
    bool getProperty(const std::string& key, PropValue& out) const;
    bool setProperty(const std::string& key, const PropValue& value);

    std::string geometryKey() const;

protected:
    Request(std::optional<Vec3> coordinates, std::optional<Vec3> rotation,
            std::optional<Vec3> rotationSpeed, std::optional<Vec4> color, std::string name);

    virtual bool getShapeProperty(const std::string& key, PropValue& out) const = 0;
    virtual void setShapeProperty(const std::string& key, const PropValue& value) = 0;

private:
    int id_;
    unsigned version_ = 0;
};

using RequestPtr = std::shared_ptr<Request>;

RequestPtr makeDefaultRequest(RequestType type);
const char* requestTypeKey(RequestType type);
void setDefaultNameResolver(Message::Resolver resolver);
const std::vector<RequestType>& allRequestTypes();
bool requestTypeFromName(const std::string& typeName, RequestType& out);

class CubeRequest : public Request {
public:
    float side = 1.4f;

    explicit CubeRequest(std::optional<float> side = std::nullopt,
                         std::optional<Vec3> coordinates = std::nullopt,
                         std::optional<Vec3> rotation = std::nullopt,
                         std::optional<Vec3> rotationSpeed = std::nullopt,
                         std::optional<Vec4> color = std::nullopt);

    RequestType type() const override { return RequestType::Cube; }
    const char* typeName() const override { return "CubeRequest"; }

    std::vector<PropertyDesc> shapeProperties() const override;

protected:
    bool getShapeProperty(const std::string& key, PropValue& out) const override;
    void setShapeProperty(const std::string& key, const PropValue& value) override;

private:
    static inline int count_ = 0;
};

class CylinderRequest : public Request {
public:
    float R = 0.6f;
    float H = 1.5f;
    int segments = 32;

    CylinderRequest(std::optional<float> r = std::nullopt, std::optional<float> h = std::nullopt,
                    std::optional<int> segments = std::nullopt,
                    std::optional<Vec3> coordinates = std::nullopt,
                    std::optional<Vec3> rotation = std::nullopt,
                    std::optional<Vec3> rotationSpeed = std::nullopt,
                    std::optional<Vec4> color = std::nullopt);

    RequestType type() const override { return RequestType::Cylinder; }
    const char* typeName() const override { return "CylinderRequest"; }

    std::vector<PropertyDesc> shapeProperties() const override;

protected:
    bool getShapeProperty(const std::string& key, PropValue& out) const override;
    void setShapeProperty(const std::string& key, const PropValue& value) override;

private:
    static inline int count_ = 0;
};

class SphereRequest : public Request {
public:
    float R = 1.4f;
    int slices = 32;
    int stacks = 32;

    SphereRequest(std::optional<float> r = std::nullopt, std::optional<int> slices = std::nullopt,
                  std::optional<int> stacks = std::nullopt,
                  std::optional<Vec3> coordinates = std::nullopt,
                  std::optional<Vec3> rotation = std::nullopt,
                  std::optional<Vec3> rotationSpeed = std::nullopt,
                  std::optional<Vec4> color = std::nullopt);

    RequestType type() const override { return RequestType::Sphere; }
    const char* typeName() const override { return "SphereRequest"; }

    std::vector<PropertyDesc> shapeProperties() const override;

protected:
    bool getShapeProperty(const std::string& key, PropValue& out) const override;
    void setShapeProperty(const std::string& key, const PropValue& value) override;

private:
    static inline int count_ = 0;
};

class TorusRequest : public Request {
public:
    float R = 1.4f;  // большой радиус
    float r = 0.8f;  // малый
    int segments = 32;
    int sides = 32;

    TorusRequest(std::optional<float> bigR = std::nullopt, std::optional<float> smallR = std::nullopt,
                 std::optional<int> segments = std::nullopt, std::optional<int> sides = std::nullopt,
                 std::optional<Vec3> coordinates = std::nullopt,
                 std::optional<Vec3> rotation = std::nullopt,
                 std::optional<Vec3> rotationSpeed = std::nullopt,
                 std::optional<Vec4> color = std::nullopt);

    RequestType type() const override { return RequestType::Torus; }
    const char* typeName() const override { return "TorusRequest"; }

    std::vector<PropertyDesc> shapeProperties() const override;

protected:
    bool getShapeProperty(const std::string& key, PropValue& out) const override;
    void setShapeProperty(const std::string& key, const PropValue& value) override;

private:
    static inline int count_ = 0;
};

class Star2DRequest : public Request {
public:
    float outerRadius = 1.4f;
    float innerRadius = 0.6f;
    float thickness = 0.4f;
    int points = 5;

    Star2DRequest(std::optional<float> outerRadius = std::nullopt,
                  std::optional<float> innerRadius = std::nullopt,
                  std::optional<float> thickness = std::nullopt,
                  std::optional<int> points = std::nullopt,
                  std::optional<Vec3> coordinates = std::nullopt,
                  std::optional<Vec3> rotation = std::nullopt,
                  std::optional<Vec3> rotationSpeed = std::nullopt,
                  std::optional<Vec4> color = std::nullopt);

    RequestType type() const override { return RequestType::Star2D; }
    const char* typeName() const override { return "Star2DRequest"; }

    std::vector<PropertyDesc> shapeProperties() const override;

protected:
    bool getShapeProperty(const std::string& key, PropValue& out) const override;
    void setShapeProperty(const std::string& key, const PropValue& value) override;

private:
    static inline int count_ = 0;
};
