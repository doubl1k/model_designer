#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>
#include <set>
#include <string>

#include "Geometry.h"
#include "SampleScenes.h"
#include "PrimitiveSerializer.h"
#include "Requests.h"

namespace PS = PrimitiveSerializer;

static int g_failed = 0;
static int g_checks = 0;

#define CHECK(cond)                                                                 \
do {                                                                            \
        ++g_checks;                                                                 \
        if (!(cond)) {                                                              \
            ++g_failed;                                                             \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
    }                                                                           \
} while (0)

#define CHECK_EQ_STR(a, b)                                                                         \
    do {                                                                                           \
        ++g_checks;                                                                                \
        const std::string _a = (a), _b = (b);                                                      \
        if (_a != _b) {                                                                            \
            ++g_failed;                                                                            \
            std::printf("  FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); \
    }                                                                                          \
} while (0)

    static bool throwsSerializerError(const std::function<void()>& fn) {
        try {
            fn();
        } catch (const PS::SerializerError&) {
            return true;
        }
        return false;
    }

static void run(const char* name, void (*fn)()) {
    const int before = g_failed;
    fn();
    std::printf("[%s] %s\n", g_failed == before ? " ok " : "FAIL", name);
}

static std::size_t maxIndex(const geom::Indices& idx) {
    std::size_t m = 0;
    for (auto i : idx) m = i > m ? i : m;
    return m;
}

static void checkNormalsUnit(const geom::Vertices& v) {
    CHECK(v.size() % 6 == 0);
    for (std::size_t i = 0; i + 5 < v.size(); i += 6) {
        const float len = std::sqrt(v[i + 3] * v[i + 3] + v[i + 4] * v[i + 4] + v[i + 5] * v[i + 5]);
        if (std::fabs(len - 1.0f) > 1e-4f) {
            CHECK(false && "normal is not unit length");
            return;
        }
        CHECK(true);
    }
}

static void testGeometryCube() {
    const auto v = geom::cube::generateVerticesNormal(2.0f);
    CHECK(v.size() == 36 * 6);
    checkNormalsUnit(v);
    for (std::size_t i = 0; i < v.size(); i += 6) {
        CHECK(std::fabs(v[i]) == 1.0f && std::fabs(v[i + 1]) == 1.0f && std::fabs(v[i + 2]) == 1.0f);
        const float dot = v[i] * v[i + 3] + v[i + 1] * v[i + 4] + v[i + 2] * v[i + 5];
        CHECK(dot == 1.0f);
    }
    CHECK(geom::cube::generateVertices8(2.0f).size() == 8 * 3);
    const auto idx = geom::cube::generateIndices();
    CHECK(idx.size() == 36);
    CHECK(maxIndex(idx) == 7);
}

static void testGeometryCylinder() {
    for (int segments : {3, 8, 24, 32}) {
        const auto v = geom::cylinder::generateVerticesNormal(1.2f, 2.0f, segments);
        const auto idx = geom::cylinder::generateIndices(segments);
        CHECK(v.size() / 6 == static_cast<std::size_t>(2 * (segments + 1) + 2 * segments));
        CHECK(idx.size() == static_cast<std::size_t>(segments * 12));
        CHECK(maxIndex(idx) < v.size() / 6);
        checkNormalsUnit(v);
    }
}

static void testGeometrySphere() {
    for (auto [slices, stacks] : {std::pair<int, int>{4, 4}, {16, 16}, {32, 32}, {10, 20}}) {
        const auto v = geom::sphere::generateVerticesNormal(1.5f, slices, stacks);
        const auto idx = geom::sphere::generateIndices(slices, stacks);
        CHECK(v.size() / 6 == static_cast<std::size_t>((slices + 1) * (stacks + 1)));
        CHECK(idx.size() == static_cast<std::size_t>(slices * stacks * 6));
        CHECK(maxIndex(idx) < v.size() / 6);
        checkNormalsUnit(v);
        for (std::size_t i = 0; i < v.size(); i += 6) {
            const float r = std::sqrt(v[i] * v[i] + v[i + 1] * v[i + 1] + v[i + 2] * v[i + 2]);
            CHECK(std::fabs(r - 1.5f) < 1e-4f);
        }
    }
}

static void testGeometryTorus() {
    const float R = 1.2f, r = 0.7f;
    for (auto [segments, sides] : {std::pair<int, int>{8, 8}, {32, 32}, {48, 24}}) {
        const auto v = geom::torus::generateVerticesNormal(R, r, segments, sides);
        const auto idx = geom::torus::generateIndices(segments, sides);
        CHECK(v.size() / 6 == static_cast<std::size_t>((segments + 1) * (sides + 1)));
        CHECK(idx.size() == static_cast<std::size_t>(segments * sides * 6));
        CHECK(maxIndex(idx) < v.size() / 6);
        checkNormalsUnit(v);
        for (std::size_t i = 0; i < v.size(); i += 6) {
            const float d = std::sqrt(v[i] * v[i] + v[i + 2] * v[i + 2]) - R;
            CHECK(std::fabs(d * d + v[i + 1] * v[i + 1] - r * r) < 1e-3f);
        }
    }
    const auto withN = geom::torus::generateVerticesNormal(R, r, 8, 8);
    const auto pos = geom::torus::generateVertices(R, r, 8, 8);
    CHECK(pos.size() == withN.size() / 2);
    for (std::size_t i = 0; i < pos.size() / 3; ++i) {
        CHECK(pos[i * 3] == withN[i * 6] && pos[i * 3 + 1] == withN[i * 6 + 1] && pos[i * 3 + 2] == withN[i * 6 + 2]);
    }
}

static void testGeometryStar() {
    for (int points : {3, 5, 8, 12}) {
        const auto v = geom::star::generateVerticesNormal(1.5f, 0.8f, points, 0.3f);
        const auto idx = geom::star::generateIndices(points);
        CHECK(v.size() / 6 == static_cast<std::size_t>(2 * (2 * points + 1) + 4 * points));
        CHECK(idx.size() == static_cast<std::size_t>(24 * points));
        CHECK(maxIndex(idx) < v.size() / 6);
        checkNormalsUnit(v);
    }
}

static void testFloatFormat() {
    CHECK_EQ_STR(PS::formatFloat(0.0f), "0");
    CHECK_EQ_STR(PS::formatFloat(0.5f), "0.5");
    CHECK_EQ_STR(PS::formatFloat(1.4f), "1.4");
    CHECK_EQ_STR(PS::formatFloat(-0.1f), "-0.1");
    CHECK_EQ_STR(PS::formatFloat(100.0f), "100");
    CHECK_EQ_STR(PS::formatFloat(20.0f), "20");
    CHECK_EQ_STR(PS::formatFloat(1234.5f), "1234.5");
    CHECK_EQ_STR(PS::formatFloat(0.001f), "0.001");
    CHECK_EQ_STR(PS::formatFloat(1e-5f), "1E-05");
    CHECK_EQ_STR(PS::formatFloat(1.5e20f), "1.5E+20");

    std::mt19937 gen(12345);
    std::uniform_real_distribution<float> uni(-1000.0f, 1000.0f);
    std::uniform_int_distribution<std::uint32_t> bits;
    for (int i = 0; i < 20000; ++i) {
        float v = (i % 2 == 0) ? uni(gen) : 0.0f;
        if (i % 2 == 1) {
            std::uint32_t b = bits(gen);
            std::memcpy(&v, &b, sizeof v);
            if (!std::isfinite(v)) continue;
        }
        const float back = PS::parseFloat(PS::formatFloat(v));
        if (back != v) {
            std::printf("  round trip failed: %.9g -> %s -> %.9g\n", v, PS::formatFloat(v).c_str(), back);
            CHECK(false);
            break;
        }
        CHECK(true);
    }

    CHECK(PS::parseFloat("1E-05") == 1e-5f);
    CHECK(PS::parseFloat("  2.5 ") == 2.5f);
    CHECK(PS::parseFloat("-3") == -3.0f);
    CHECK(throwsSerializerError([] { PS::parseFloat("1,5"); }));
    CHECK(throwsSerializerError([] { PS::parseFloat("abc"); }));
    CHECK(throwsSerializerError([] { PS::parseFloat("1.5f"); }));
    CHECK(throwsSerializerError([] { PS::parseFloat(""); }));

    CHECK(PS::parseInt("32") == 32);
    CHECK(PS::parseInt(" +7 ") == 7);
    CHECK(PS::parseInt("-4") == -4);
    CHECK(throwsSerializerError([] { PS::parseInt("3.5"); }));
    CHECK(throwsSerializerError([] { PS::parseInt(""); }));
}

static void expectBase(const Request& a, const Request& b) {
    CHECK(a.type() == b.type());
    CHECK(a.coordinates == b.coordinates);
    CHECK(a.rotation == b.rotation);
    CHECK(a.rotationSpeed == b.rotationSpeed);
    CHECK(a.color == b.color);
}

static void expectSame(const Request& a, const Request& b) {
    expectBase(a, b);
    if (a.type() != b.type()) return;
    switch (a.type()) {
    case RequestType::Cube:
        CHECK(static_cast<const CubeRequest&>(a).side == static_cast<const CubeRequest&>(b).side);
        break;
    case RequestType::Torus: {
        auto& x = static_cast<const TorusRequest&>(a);
        auto& y = static_cast<const TorusRequest&>(b);
        CHECK(x.R == y.R && x.r == y.r && x.segments == y.segments && x.sides == y.sides);
        break;
    }
    case RequestType::Cylinder: {
        auto& x = static_cast<const CylinderRequest&>(a);
        auto& y = static_cast<const CylinderRequest&>(b);
        CHECK(x.R == y.R && x.H == y.H && x.segments == y.segments);
        break;
    }
    case RequestType::Sphere: {
        auto& x = static_cast<const SphereRequest&>(a);
        auto& y = static_cast<const SphereRequest&>(b);
        CHECK(x.R == y.R && x.slices == y.slices && x.stacks == y.stacks);
        break;
    }
    case RequestType::Star2D: {
        auto& x = static_cast<const Star2DRequest&>(a);
        auto& y = static_cast<const Star2DRequest&>(b);
        CHECK(x.outerRadius == y.outerRadius && x.innerRadius == y.innerRadius &&
              x.thickness == y.thickness && x.points == y.points);
        break;
    }
    }
}

static std::vector<RequestPtr> sampleRequests() {
    const Vec3 pos{1.25f, -2.5f, 3.125f}, rot{10.f, 20.f, 30.5f}, spd{0.1f, 0.25f, 0.3333333f};
    const Vec4 col{0.2f, 0.4f, 0.8f, 1.0f};
    return {
        std::make_shared<CubeRequest>(2.0f, pos, rot, spd, col),
        std::make_shared<TorusRequest>(1.8f, 0.6f, 48, 24, pos, rot, spd, col),
        std::make_shared<CylinderRequest>(1.2f, 2.5f, 24, pos, rot, spd, col),
        std::make_shared<SphereRequest>(1.5f, 16, 12, pos, rot, spd, col),
        std::make_shared<Star2DRequest>(1.2f, 0.5f, 0.3f, 8, pos, rot, spd, col),
    };
}

static void testSerializerRoundTrip() {
    for (const auto& original : sampleRequests()) {
        const auto text = PS::toText(*original);
        const auto restored = PS::fromText(text);
        expectSame(*original, *restored);
        CHECK(restored->id() != original->id());
    }

    const auto all = sampleRequests();
    const auto csv = PS::toCsv(all);
    const auto restored = PS::fromCsv(csv);
    CHECK(restored.size() == all.size());
    for (std::size_t i = 0; i < std::min(all.size(), restored.size()); ++i) expectSame(*all[i], *restored[i]);

    CHECK(PS::fromCsv(PS::toCsv({})).empty());
}

static void testSerializerFormat() {
    CubeRequest cube(1.4f, Vec3{1, 2, 3}, Vec3{0, 0, 0}, Vec3{0.5f, 0.5f, 0.5f}, Vec4{1, 1, 1, 1});
    const std::string text = PS::toText(cube);
    CHECK_EQ_STR(text,
                 std::string("Type=CubeRequest\nName=") + cube.name +
                     "\nCoordinates=1;2;3\nRotation=0;0;0\nRotationSpeed=0.5;0.5;0.5\nColor=1;1;1;1\nSide=1.4\n");

    const std::string csv = PS::toCsv({std::make_shared<CubeRequest>(1.4f, Vec3{1, 2, 3}, Vec3{0, 0, 0},
                                                                     Vec3{0.5f, 0.5f, 0.5f}, Vec4{1, 1, 1, 1})});
    CHECK(csv.compare(0, 3, "\xEF\xBB\xBF") == 0);
    const auto nl = csv.find('\n');
    CHECK_EQ_STR(csv.substr(3, nl - 3),
                 "Type;Name;PosX;PosY;PosZ;RotX;RotY;RotZ;RotSpeedX;RotSpeedY;RotSpeedZ;"
                 "ColorR;ColorG;ColorB;ColorA;Param1;Param2;Param3;Param4;,Param5");
    const std::string row = csv.substr(nl + 1);
    CHECK(row.rfind("CubeRequest;\"", 0) == 0);
    CHECK(row.size() > 20 && row.substr(row.size() - 1) == "\n");
    CHECK(row.find("\";1;2;3;0;0;0;0.5;0.5;0.5;1;1;1;1;1.4;;;;\n") != std::string::npos);

    const std::string csharpTxt =
        "Type=SphereRequest\r\nName=Сфера #1\r\nCoordinates=0;1.5;-2\r\nRotation=0;0;0\r\n"
        "RotationSpeed=1E-05;0.3;0.2\r\nColor=0.2;0.6;0.8;1\r\nR=1.5\r\nSlices=16\r\nStacks=8\r\n";
    const auto sphere = PS::fromText(csharpTxt);
    CHECK(sphere->type() == RequestType::Sphere);
    auto& s = static_cast<const SphereRequest&>(*sphere);
    CHECK(s.R == 1.5f && s.slices == 16 && s.stacks == 8);
    CHECK(sphere->rotationSpeed.x == 1e-5f);
    CHECK(sphere->coordinates == (Vec3{0, 1.5f, -2}));

    const std::string csharpCsv =
        "\xEF\xBB\xBF"
        "Type;Name;PosX;PosY;PosZ;RotX;RotY;RotZ;RotSpeedX;RotSpeedY;RotSpeedZ;ColorR;ColorG;ColorB;ColorA;"
        "Param1;Param2;Param3;Param4;,Param5\r\n"
        "CubeRequest;\"Куб #1\";0;0;0;0;0;0;0;0;0;1;1;1;1;2;;;;\r\n"
        "Star2DRequest;\"Звезда #0\";0;0;0;0;0;0;0;0;0;1;1;1;1;1.4;0.6;0.4;5;\r\n"
        "\r\n"
        "BogusRequest;\"x\";0;0;0;0;0;0;0;0;0;1;1;1;1;;;;;\r\n"
        "ShortLine;1;2\r\n";
    const auto rows = PS::fromCsv(csharpCsv);
    CHECK(rows.size() == 2);
    if (rows.size() == 2) {
        CHECK(rows[0]->type() == RequestType::Cube);
        CHECK(static_cast<const CubeRequest&>(*rows[0]).side == 2.0f);
        CHECK(rows[1]->type() == RequestType::Star2D);
        CHECK(static_cast<const Star2DRequest&>(*rows[1]).points == 5);
    }

    const auto defaults = PS::fromText(
        "Type=CylinderRequest\nCoordinates=0;0;0\nRotation=0;0;0\nRotationSpeed=0;0;0\nColor=1;1;1;1\n");
    auto& cyl = static_cast<const CylinderRequest&>(*defaults);
    CHECK(cyl.R == 0.6f && cyl.H == 1.5f && cyl.segments == 32);
}

static void testSerializerErrors() {
    CHECK(throwsSerializerError([] { PS::fromText(""); }));
    CHECK(throwsSerializerError([] { PS::fromText("Type=CubeRequest\n"); }));
    CHECK(throwsSerializerError([] {
        PS::fromText("Type=Foo\nCoordinates=0;0;0\nRotation=0;0;0\nRotationSpeed=0;0;0\nColor=1;1;1;1\n");
    }));
    CHECK(throwsSerializerError([] {
        PS::fromText("Type=CubeRequest\nCoordinates=0;0\nRotation=0;0;0\nRotationSpeed=0;0;0\nColor=1;1;1;1\n");
    }));
    CHECK(throwsSerializerError([] {
        PS::fromText("Type=CubeRequest\nCoordinates=0;0;0\nRotation=0;0;0\nRotationSpeed=0;0;0\nColor=1;1;1;1\nSide=abc\n");
    }));

    const std::string bad =
        "header\nCubeRequest;\"a\";0;0;0;0;0;0;0;0;0;1;1;1;1;2;;;;\nCubeRequest;\"b\";0;x;0;0;0;0;0;0;0;1;1;1;1;2;;;;\n";
    bool ok = false;
    try {
        PS::fromCsv(bad);
    } catch (const PS::SerializerError& e) {
        const Message& m = e.message();
        ok = m.key() == "parse.csvLine" && !m.args().empty() && m.args()[0].text == "3";
    }
    CHECK(ok);
}

static void testPerformanceScene() {
    const auto list = generatePerformanceTest();
    CHECK(list.size() == 1900);

    int cubes = 0, tori = 0, spheres = 0;
    std::set<int> ids;
    for (const auto& p : list) {
        ids.insert(p->id());
        if (p->type() == RequestType::Cube) ++cubes;
        if (p->type() == RequestType::Torus) ++tori;
        if (p->type() == RequestType::Sphere) ++spheres;
    }
    CHECK(cubes == 1300 && tori == 300 && spheres == 300);
    CHECK(ids.size() == 1900);

    const auto& first = *list[0];
    CHECK(std::fabs(first.coordinates.y - 14.95f) < 0.01f);
    CHECK(std::fabs(first.coordinates.x - 1.2237f) < 0.01f);
    CHECK(std::fabs(first.coordinates.z) < 1e-3f);
    for (int i = 0; i < 300; ++i) {
        const auto& c = list[i]->coordinates;
        CHECK(std::fabs(std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z) - 15.0f) < 0.01f);
    }
    const auto& smallCube = static_cast<const CubeRequest&>(*list[600]);
    CHECK(smallCube.coordinates == (Vec3{-35.0f, 5.0f, -35.0f}));
    CHECK(std::fabs(smallCube.side - 0.9f) < 1e-6f);
    CHECK(std::fabs(static_cast<const SphereRequest&>(*list[1600]).R - 1.6f) < 1e-6f);
    for (const auto& p : list) CHECK(p->scale == (Vec3{1, 1, 1}));
}

int main() {
    run("geometry: cube", testGeometryCube);
    run("geometry: cylinder", testGeometryCylinder);
    run("geometry: sphere", testGeometrySphere);
    run("geometry: torus", testGeometryTorus);
    run("geometry: star", testGeometryStar);
    run("numbers: format/parse", testFloatFormat);
    run("serializer: round trip", testSerializerRoundTrip);
    run("serializer: C# compatible format", testSerializerFormat);
    run("serializer: errors", testSerializerErrors);
    run("performance scene", testPerformanceScene);

    std::printf("\n%d checks, %d failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}