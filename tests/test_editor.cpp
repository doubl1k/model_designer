#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include "Camera.h"
#include "EditorViewModel.h"
#include "Json.h"
#include "SampleScenes.h"
#include "Scene.h"
#include "SceneSerializer.h"
#include "Undo.h"

static int g_failed = 0;
static int g_checks = 0;

#define CHECK(cond)                                                       \
do {                                                                  \
        ++g_checks;                                                       \
        if (!(cond)) {                                                    \
            ++g_failed;                                                   \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                                 \
} while (0)

    static bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }
static bool near(const Vec3& a, const Vec3& b, float eps = 1e-4f) {
    return near(a.x, b.x, eps) && near(a.y, b.y, eps) && near(a.z, b.z, eps);
}

static bool throwsAny(const std::function<void()>& fn) {
    try {
        fn();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

static void run(const char* name, void (*fn)()) {
    const int before = g_failed;
    fn();
    std::printf("[%s] %s\n", g_failed == before ? " ok " : "FAIL", name);
}

static void testDefaults() {
    for (RequestType t : allRequestTypes()) {
        auto r = makeDefaultRequest(t);
        CHECK(r != nullptr);
        CHECK(r->scale == (Vec3{1, 1, 1}));
        CHECK(r->rotationSpeed == (Vec3{0, 0, 0}));
        CHECK(r->color.w == 1.0f);
        CHECK(!r->name.empty());
        RequestType back;
        CHECK(requestTypeFromName(r->typeName(), back) && back == t);
    }
    RequestType dummy;
    CHECK(!requestTypeFromName("NoSuchRequest", dummy));
}

static void testPropertyDescriptions() {
    auto cube = makeDefaultRequest(RequestType::Cube);
    const auto props = cube->properties();
    CHECK(props.size() == 7);
    CHECK(props[0].key == "name" && props[0].kind == PropKind::Text);
    CHECK(props[4].key == "scale" && props[4].kind == PropKind::Vec3);
    CHECK(props.back().key == "side" && props.back().group == "shape");

    CHECK(makeDefaultRequest(RequestType::Torus)->properties().size() == 6 + 4);
    CHECK(makeDefaultRequest(RequestType::Star2D)->properties().size() == 6 + 4);
    CHECK(makeDefaultRequest(RequestType::Sphere)->properties().size() == 6 + 3);
    CHECK(makeDefaultRequest(RequestType::Cylinder)->properties().size() == 6 + 3);

    for (RequestType t : allRequestTypes()) {
        auto r = makeDefaultRequest(t);
        for (const auto& d : r->properties()) {
            PropValue v;
            CHECK(r->getProperty(d.key, v));
        }
        PropValue v;
        CHECK(!r->getProperty("nope", v));
        CHECK(!r->setProperty("nope", PropValue::scalar(1)));
    }
}

static void testSetProperty() {
    auto c = std::make_shared<CubeRequest>();
    const unsigned v0 = c->version();

    CHECK(c->setProperty("position", PropValue::vec3({1, 2, 3})));
    CHECK(c->coordinates == (Vec3{1, 2, 3}));
    CHECK(c->version() == v0 + 1);

    CHECK(c->setProperty("position", PropValue::vec3({1, 2, 3})));
    CHECK(c->version() == v0 + 1);

    CHECK(c->setProperty("scale", PropValue::vec3({-5, 0, 2000})));
    CHECK(near(c->scale.x, 0.01f) && near(c->scale.y, 0.01f) && near(c->scale.z, 1000.0f));
    CHECK(c->setProperty("color", PropValue::color({2, -1, 0.5f, 5})));
    CHECK(c->color == (Vec4{1, 0, 0.5f, 1}));
    CHECK(c->setProperty("side", PropValue::scalar(-3)));
    CHECK(near(c->side, 0.01f));

    const Vec3 pos = c->coordinates;
    CHECK(!c->setProperty("position", PropValue::vec3({std::nanf(""), 0, 0})));
    CHECK(!c->setProperty("position", PropValue::vec3({INFINITY, 0, 0})));
    CHECK(c->coordinates == pos);

    CHECK(c->setProperty("name", PropValue::text("Мой куб")));
    CHECK(c->name == "Мой куб");

    auto cyl = std::make_shared<CylinderRequest>();
    CHECK(cyl->setProperty("segments", PropValue::scalar(7.6f)));
    CHECK(cyl->segments == 8);
    CHECK(cyl->setProperty("segments", PropValue::scalar(1)));
    CHECK(cyl->segments == 3);
    CHECK(cyl->setProperty("segments", PropValue::scalar(9999)));
    CHECK(cyl->segments == 256);
}

static void testGeometryKey() {
    auto a = std::make_shared<CubeRequest>(1.0f);
    auto b = std::make_shared<CubeRequest>(1.0f);
    CHECK(a->geometryKey() == b->geometryKey());
    b->setProperty("position", PropValue::vec3({9, 9, 9}));
    b->setProperty("scale", PropValue::vec3({2, 3, 4}));
    b->setProperty("color", PropValue::color({0, 0, 0, 1}));
    CHECK(a->geometryKey() == b->geometryKey());
    b->setProperty("side", PropValue::scalar(2.0f));
    CHECK(a->geometryKey() != b->geometryKey());
    CHECK(makeDefaultRequest(RequestType::Cube)->geometryKey() != makeDefaultRequest(RequestType::Sphere)->geometryKey());
}

struct Recorder {
    std::vector<SceneEvent> events;
    int token = 0;
    explicit Recorder(Scene& s) { token = s.addListener([this](const SceneEvent& e) { events.push_back(e); }); }
};

static void testSceneEvents() {
    Scene scene;
    Recorder rec(scene);
    auto a = makeDefaultRequest(RequestType::Cube);
    auto b = makeDefaultRequest(RequestType::Sphere);

    scene.insert(-1, a);
    scene.insert(0, b);
    CHECK(scene.size() == 2);
    CHECK(scene.items()[0] == b && scene.items()[1] == a);
    CHECK(scene.indexOf(a->id()) == 1);
    CHECK(scene.find(b->id()) == b);

    scene.insert(-1, a);
    CHECK(scene.size() == 2);

    CHECK(rec.events.size() == 2);
    CHECK(rec.events[0].kind == SceneEvent::Kind::Added && rec.events[0].id == a->id());

    const unsigned revision = scene.revision();
    PropValue oldV, newV;
    CHECK(scene.setProperty(a->id(), "position", PropValue::vec3({1, 2, 3}), &oldV, &newV));
    CHECK(rec.events.back().kind == SceneEvent::Kind::Changed && rec.events.back().key == "position");
    CHECK(oldV.asVec3() == (Vec3{0, 0, 0}) && newV.asVec3() == (Vec3{1, 2, 3}));
    CHECK(scene.revision() == revision + 1);

    const std::size_t n = rec.events.size();
    CHECK(scene.setProperty(a->id(), "position", PropValue::vec3({1, 2, 3})));
    CHECK(rec.events.size() == n);
    CHECK(!scene.setProperty(9999, "position", PropValue::vec3({})));
    CHECK(!scene.setProperty(a->id(), "nope", PropValue::vec3({})));

    int index = -2;
    auto removed = scene.remove(a->id(), &index);
    CHECK(removed == a && index == 1 && scene.size() == 1);
    CHECK(rec.events.back().kind == SceneEvent::Kind::Removed);
    CHECK(scene.remove(a->id()) == nullptr);

    const unsigned structure = scene.structureRevision();
    scene.reset({}, SceneSettings{});
    CHECK(scene.size() == 0 && scene.structureRevision() == structure + 1);
    CHECK(rec.events.back().kind == SceneEvent::Kind::Reset);

    scene.removeListener(rec.token);
    const std::size_t m = rec.events.size();
    scene.insert(-1, makeDefaultRequest(RequestType::Cube));
    CHECK(rec.events.size() == m);
}

static void testSceneSettings() {
    Scene scene;
    Recorder rec(scene);
    CHECK(scene.settings().ambientStrength == 0.3f);
    CHECK(scene.setSetting("background", PropValue::color({0.1f, 0.2f, 0.3f, 1})));
    CHECK(scene.settings().background == (Vec4{0.1f, 0.2f, 0.3f, 1}));
    CHECK(rec.events.back().kind == SceneEvent::Kind::Settings && rec.events.back().key == "background");
    CHECK(scene.setSetting("ambientStrength", PropValue::scalar(7.0f)));
    CHECK(scene.settings().ambientStrength == 1.0f);
    CHECK(scene.setSetting("showGrid", PropValue::scalar(0)));
    CHECK(!scene.settings().showGrid);
    CHECK(!scene.setSetting("nope", PropValue::scalar(0)));
    const std::size_t n = rec.events.size();
    CHECK(scene.setSetting("showGrid", PropValue::scalar(0)));
    CHECK(rec.events.size() == n);
}

namespace {
struct IntCommand : Command {
    int* target;
    int oldV, newV;
    IntCommand(int* t, int o, int n) : target(t), oldV(o), newV(n) {}
    void redo() override { *target = newV; }
    void undo() override { *target = oldV; }
    Message text() const override { return Message("set"); }
    bool mergeWith(const Command& other) override {
        const auto* o = dynamic_cast<const IntCommand*>(&other);
        if (!o || o->target != target) return false;
        newV = o->newV;
        return true;
    }
};
}

static void testUndoStack() {
    UndoStack stack;
    int value = 0;
    CHECK(!stack.canUndo() && !stack.canRedo() && stack.isClean());

    stack.push(std::make_unique<IntCommand>(&value, 0, 1));
    stack.push(std::make_unique<IntCommand>(&value, 1, 2));
    CHECK(value == 2 && stack.canUndo() && !stack.canRedo() && !stack.isClean());
    stack.undo();
    CHECK(value == 1 && stack.canRedo());
    stack.redo();
    CHECK(value == 2);
    stack.undo();
    stack.undo();
    stack.undo();
    CHECK(value == 0 && !stack.canUndo() && stack.isClean());

    stack.redo();
    CHECK(value == 1);
    stack.undo();
    stack.push(std::make_unique<IntCommand>(&value, 0, 5));
    CHECK(!stack.canRedo() && value == 5);

    stack.clear();
    value = 0;
    stack.push(std::make_unique<IntCommand>(&value, 0, 1), true);
    stack.push(std::make_unique<IntCommand>(&value, 1, 2), true);
    stack.push(std::make_unique<IntCommand>(&value, 2, 3), true);
    CHECK(value == 3);
    stack.undo();
    CHECK(value == 0 && !stack.canUndo());
    stack.redo();
    CHECK(value == 3);

    stack.clear();
    value = 0;
    stack.push(std::make_unique<IntCommand>(&value, 0, 1), true);
    stack.breakMerge();
    stack.push(std::make_unique<IntCommand>(&value, 1, 2), true);
    stack.undo();
    CHECK(value == 1);
    stack.undo();
    CHECK(value == 0);

    stack.clear();
    value = 0;
    stack.push(std::make_unique<IntCommand>(&value, 0, 1), true);
    stack.setClean();
    CHECK(stack.isClean());
    stack.push(std::make_unique<IntCommand>(&value, 1, 2), true);
    CHECK(!stack.isClean());
    stack.undo();
    CHECK(value == 1 && stack.isClean());
    stack.redo();
    CHECK(!stack.isClean());

    UndoStack limited;
    limited.setLimit(3);
    int v = 0;
    for (int i = 1; i <= 10; ++i) limited.push(std::make_unique<IntCommand>(&v, i - 1, i));
    int undone = 0;
    while (limited.canUndo()) {
        limited.undo();
        ++undone;
    }
    CHECK(undone == 3 && v == 7);

    UndoStack s2;
    int calls = 0;
    s2.setListener([&] { ++calls; });
    s2.push(std::make_unique<IntCommand>(&v, 0, 1));
    s2.undo();
    s2.redo();
    CHECK(calls == 3);
}

static void testJson() {
    using json::Value;
    Value root = Value::object();
    root.set("s", Value::string("a\"b\\c\n\tЖук\u00e9"));
    root.set("n", Value::number(1.5));
    root.set("f", Value::number(0.8f));
    root.set("b", Value::boolean(true));
    root.set("z", Value());
    Value arr = Value::array();
    arr.push(Value::number(1.0));
    arr.push(Value::number(-2.5e-7));
    root.set("a", arr);

    for (bool pretty : {true, false}) {
        const std::string text = json::stringify(root, pretty);
        const Value back = json::parse(text);
        CHECK(back.find("s")->asString() == root.find("s")->asString());
        CHECK(back.find("n")->asNumber() == 1.5);
        CHECK(back.find("b")->asBool());
        CHECK(back.find("z")->isNull());
        CHECK(back.find("a")->size() == 2);
        CHECK(back.find("a")->at(1).asNumber() == -2.5e-7);
        CHECK(static_cast<float>(back.find("f")->asNumber()) == 0.8f);
    }
    CHECK(json::stringify(Value::number(0.8f), false).find("0.8") == 0);
    CHECK(json::stringify(Value::number(0.8f), false) == "0.8");

    CHECK(json::parse("\"\\u0041\\u00e9\\ud83d\\ude00\"").asString() == "A\xC3\xA9\xF0\x9F\x98\x80");
    CHECK(json::parse("\xEF\xBB\xBF [1, 2 ,3] ").size() == 3);
    CHECK(json::parse("{\"a\":{\"b\":[true,false,null]}}").find("a")->find("b")->size() == 3);

    for (const char* bad : {"", "{", "[1,]", "{\"a\" 1}", "{\"a\":}", "tru", "\"abc", "1 2", "[1e]", "{'a':1}",
                            "\"\\x\"", "\"\\ud800\""}) {
        CHECK(throwsAny([&] { json::parse(bad); }));
    }
    CHECK(throwsAny([] { json::parse(std::string(1000, '[')); }));
}

static void fillSample(Scene& scene) {
    auto cube = std::make_shared<CubeRequest>(2.5f, Vec3{1, 2, 3}, Vec3{10, 20, 30}, Vec3{0.5f, 0, 0.25f},
                                              Vec4{0.1f, 0.2f, 0.3f, 1});
    cube->scale = {1, 2, 0.5f};
    cube->name = "Куб \"особый\"";
    auto star = std::make_shared<Star2DRequest>(2.0f, 0.7f, 0.3f, 7);
    auto torus = std::make_shared<TorusRequest>(1.3f, 0.4f, 24, 12);
    auto cyl = std::make_shared<CylinderRequest>(0.5f, 3.0f, 16);
    auto sph = std::make_shared<SphereRequest>(1.1f, 20, 10);
    scene.reset({cube, star, torus, cyl, sph}, SceneSettings{});
    scene.setSetting("background", PropValue::color({0.9f, 0.8f, 0.7f, 1}));
    scene.setSetting("lightPosition", PropValue::vec3({5, 6, 7}));
    scene.setSetting("lightColor", PropValue::color({1, 0.5f, 0.25f, 1}));
    scene.setSetting("ambientStrength", PropValue::scalar(0.45f));
    scene.setSetting("specularStrength", PropValue::scalar(0.15f));
    scene.setSetting("showGrid", PropValue::scalar(0));
}

static void testSceneJson() {
    Scene scene;
    fillSample(scene);

    const std::string text = SceneSerializer::toJson(scene);
    CHECK(text.find("\"format\": \"ve-scene\"") != std::string::npos);
    CHECK(text.find("\"version\": 1") != std::string::npos);

    auto data = SceneSerializer::fromJson(text);
    CHECK(data.items.size() == 5);
    CHECK(data.settings == scene.settings());

    for (std::size_t i = 0; i < 5; ++i) {
        const Request& a = *scene.items()[i];
        const Request& b = *data.items[i];
        CHECK(a.type() == b.type());
        for (const auto& d : a.properties()) {
            PropValue va, vb;
            CHECK(a.getProperty(d.key, va) && b.getProperty(d.key, vb));
            CHECK(va == vb);
        }
    }
    Scene again;
    again.reset(data.items, data.settings);
    CHECK(SceneSerializer::toJson(again) == text);

    auto minimal = SceneSerializer::fromJson(
        "{\"format\":\"ve-scene\",\"version\":1,\"future\":123,"
        "\"objects\":[{\"type\":\"CubeRequest\",\"extra\":1}]}");
    CHECK(minimal.items.size() == 1);
    CHECK(minimal.settings == SceneSettings{});
    CHECK(minimal.items[0]->scale == (Vec3{1, 1, 1}));

    auto clamped = SceneSerializer::fromJson(
        "{\"format\":\"ve-scene\",\"version\":1,\"objects\":[{\"type\":\"CubeRequest\",\"scale\":[0,0,99999],"
        "\"color\":[2,2,2]}]}");
    CHECK(near(clamped.items[0]->scale.x, 0.01f) && near(clamped.items[0]->scale.z, 1000.0f));
    CHECK(clamped.items[0]->color == (Vec4{1, 1, 1, 1}));

    const char* bad[] = {
                          "not json",
                          "[]",
                          "{\"version\":1}",
                          "{\"format\":\"other\",\"version\":1}",
                          "{\"format\":\"ve-scene\"}",
                          "{\"format\":\"ve-scene\",\"version\":99}",
                          "{\"format\":\"ve-scene\",\"version\":1,\"objects\":[{\"type\":\"Nope\"}]}",
                          "{\"format\":\"ve-scene\",\"version\":1,\"objects\":[{}]}",
                          "{\"format\":\"ve-scene\",\"version\":1,\"objects\":[{\"type\":\"CubeRequest\",\"position\":[1,2]}]}",
                          "{\"format\":\"ve-scene\",\"version\":1,\"objects\":[{\"type\":\"CubeRequest\",\"position\":\"x\"}]}",
                          "{\"format\":\"ve-scene\",\"version\":1,\"objects\":[{\"type\":\"CubeRequest\",\"shape\":{\"side\":\"big\"}}]}",
                          "{\"format\":\"ve-scene\",\"version\":1,\"objects\":5}",
                          "{\"format\":\"ve-scene\",\"version\":1,\"settings\":{\"ambientStrength\":true}}",
                          };
    for (const char* text2 : bad) {
        bool threw = false;
        try {
            SceneSerializer::fromJson(text2);
        } catch (const SceneSerializer::SerializerError&) {
            threw = true;
        }
        CHECK(threw);
    }
}

static void testLegacyImport() {
    std::vector<RequestPtr> legacy = {
                                       std::make_shared<CubeRequest>(1.5f, Vec3{1, 2, 3}, Vec3{4, 5, 6}, Vec3{0.1f, 0.2f, 0.3f}, Vec4{0.5f, 0.6f, 0.7f, 1}),
                                       std::make_shared<SphereRequest>(2.0f, 16, 8)};
    const std::string csv = PrimitiveSerializer::toCsv(legacy);
    CHECK(SceneSerializer::detectFormat(csv) == SceneSerializer::FileFormat::Csv);
    auto fromCsv = SceneSerializer::fromAny(csv);
    CHECK(fromCsv.items.size() == 2);
    CHECK(fromCsv.items[0]->scale == (Vec3{1, 1, 1}));
    CHECK(fromCsv.items[0]->coordinates == (Vec3{1, 2, 3}));
    CHECK(fromCsv.items[0]->rotationSpeed == (Vec3{0.1f, 0.2f, 0.3f}));
    CHECK(fromCsv.settings == SceneSettings{});

    const std::string txt = PrimitiveSerializer::toText(*legacy[0]);
    CHECK(SceneSerializer::detectFormat(txt) == SceneSerializer::FileFormat::Txt);
    CHECK(SceneSerializer::fromAny(txt).items.size() == 1);

    CHECK(SceneSerializer::detectFormat("  \n {\"a\":1}") == SceneSerializer::FileFormat::Json);
    CHECK(SceneSerializer::detectFormat("\xEF\xBB\xBF{}") == SceneSerializer::FileFormat::Json);
    CHECK(SceneSerializer::detectFormat("\xEF\xBB\xBF" "Type;Name") == SceneSerializer::FileFormat::Csv);
}

static void testCamera() {
    OrbitCamera cam;
    cam.target = {0, 0, 0};
    cam.distance = 10;
    cam.yawDeg = 0;
    cam.pitchDeg = 0;
    CHECK(near(cam.position(), Vec3{0, 0, 10}));
    CHECK(near(cam.forward(), Vec3{0, 0, -1}));
    CHECK(near(cam.right(), Vec3{1, 0, 0}));
    CHECK(near(cam.up(), Vec3{0, 1, 0}));

    cam.yawDeg = 37;
    cam.pitchDeg = 41;
    CHECK(near(length(cam.forward()), 1) && near(length(cam.right()), 1) && near(length(cam.up()), 1));
    CHECK(near(dot(cam.forward(), cam.right()), 0) && near(dot(cam.forward(), cam.up()), 0));
    CHECK(near(length(cam.position() - cam.target), 10, 1e-3f));

    cam.orbit(0, 100000);
    CHECK(cam.pitchDeg <= 89.0f);
    cam.orbit(0, -1000000);
    CHECK(cam.pitchDeg >= -89.0f);
    cam.orbit(100000, 0);
    CHECK(cam.yawDeg > -180.0f && cam.yawDeg <= 180.0f);
    CHECK(std::isfinite(cam.position().x));

    cam.reset();
    const float d0 = cam.distance;
    cam.zoom(1);
    CHECK(cam.distance < d0);
    cam.zoom(-1);
    CHECK(near(cam.distance, d0, 1e-3f));
    cam.zoom(1000);
    CHECK(cam.distance >= OrbitCamera::kMinDistance);
    cam.zoom(-1000);
    CHECK(cam.distance <= OrbitCamera::kMaxDistance);

    cam.reset();
    const Vec3 pos0 = cam.position();
    cam.pan(100, 0, 600);
    CHECK(near(length(cam.target), dot(cam.target, cam.right()) * (dot(cam.target, cam.right()) < 0 ? -1 : 1), 1e-3f));
    CHECK(cam.target.x < 0);
    CHECK(near(length(cam.position() - cam.target), cam.distance, 1e-3f));
    CHECK(length(cam.position() - pos0) > 0.1f);

    cam.reset();
    cam.target = {3, 4, 5};
    const Ray center = cam.screenRay(400, 300, 800, 600);
    CHECK(near(center.dir, cam.forward(), 1e-4f));
    CHECK(near(center.origin, cam.position()));
    CHECK(dot(cam.screenRay(800, 300, 800, 600).dir, cam.right()) > 0.1f);
    CHECK(dot(cam.screenRay(0, 300, 800, 600).dir, cam.right()) < -0.1f);
    CHECK(dot(cam.screenRay(400, 0, 800, 600).dir, cam.up()) > 0.1f);
    CHECK(dot(cam.screenRay(400, 600, 800, 600).dir, cam.up()) < -0.1f);
    const float halfFov = cam.fovYDeg * 0.5f * 3.14159265f / 180.0f;
    CHECK(near(std::acos(dot(cam.screenRay(400, 0, 800, 600).dir, cam.forward())), halfFov, 1e-3f));

    cam.frame({1, 2, 3}, 5);
    CHECK(cam.target == (Vec3{1, 2, 3}) && cam.distance > 5);

    Vec3 hit;
    Ray down{{0, 10, 0}, {0, -1, 0}};
    CHECK(intersectRayPlane(down, {0, 0, 0}, {0, 1, 0}, hit) && near(hit, Vec3{0, 0, 0}));
    CHECK(!intersectRayPlane(down, {0, 20, 0}, {0, 1, 0}, hit));
    CHECK(!intersectRayPlane({{0, 1, 0}, {1, 0, 0}}, {0, 0, 0}, {0, 1, 0}, hit));
    float t = 0;
    CHECK(closestParamOnLine({{5, 3, 10}, {0, 0, -1}}, {0, 3, 0}, {1, 0, 0}, t) && near(t, 5));
    CHECK(!closestParamOnLine({{0, 0, 0}, {1, 0, 0}}, {0, 1, 0}, {1, 0, 0}, t));
}

static void testVmCreateDeleteUndo() {
    EditorViewModel vm;
    unsigned flags = 0;
    vm.setListener([&](unsigned f) { flags |= f; });

    CHECK(vm.scene().size() == 0 && vm.selectedId() == 0 && !vm.dirty());

    const int id = vm.createShape(RequestType::Torus, {1, 2, 3});
    CHECK(vm.scene().size() == 1 && vm.selectedId() == id);
    CHECK(vm.selected()->coordinates == (Vec3{1, 2, 3}));
    CHECK(vm.canUndo() && vm.dirty());
    CHECK((flags & kChangeSelection) && (flags & kChangeHistory));
    CHECK(vm.undoText().key() == "history.add");

    vm.undo();
    CHECK(vm.scene().size() == 0 && vm.selectedId() == 0 && !vm.dirty());
    vm.redo();
    CHECK(vm.scene().size() == 1 && vm.selectedId() == id);

    const int id2 = vm.createShape(RequestType::Cube);
    const int id3 = vm.createShape(RequestType::Sphere);
    vm.select(id2);
    CHECK(vm.deleteSelected());
    CHECK(vm.scene().size() == 2 && vm.selectedId() == 0);
    CHECK(vm.scene().items()[0]->id() == id && vm.scene().items()[1]->id() == id3);
    vm.undo();
    CHECK(vm.scene().size() == 3 && vm.scene().items()[1]->id() == id2 && vm.selectedId() == id2);
    vm.redo();
    CHECK(vm.scene().size() == 2);
    CHECK(!vm.deleteObject(123456));
    CHECK(!vm.deleteSelected());

    vm.select(id);
    CHECK(vm.selectedId() == id);
    vm.select(99999);
    CHECK(vm.selectedId() == 0);

    for (RequestType t : allRequestTypes()) CHECK(vm.createShape(t) != 0);
}

static void testVmProperties() {
    EditorViewModel vm;
    const int id = vm.createShape(RequestType::Cube);
    CHECK(vm.setObjectProperty(id, "position", PropValue::vec3({4, 5, 6})));
    CHECK(vm.selected()->coordinates == (Vec3{4, 5, 6}));
    vm.undo();
    CHECK(vm.selected()->coordinates == (Vec3{0, 0, 0}));
    CHECK(vm.selectedId() == id);
    vm.redo();
    CHECK(vm.selected()->coordinates == (Vec3{4, 5, 6}));

    const std::string before = vm.undoText().debugString();
    CHECK(vm.setObjectProperty(id, "position", PropValue::vec3({4, 5, 6})));
    CHECK(vm.undoText().debugString() == before);
    CHECK(!vm.setObjectProperty(id, "nope", PropValue::scalar(1)));
    CHECK(!vm.setObjectProperty(id, "position", PropValue::vec3({std::nanf(""), 0, 0})));
    CHECK(!vm.setObjectProperty(777, "position", PropValue::vec3({})));

    CHECK(vm.setSelectedProperty("scale", PropValue::vec3({2, 1, 0.5f})));
    CHECK(vm.selected()->scale == (Vec3{2, 1, 0.5f}));
    CHECK(vm.setSelectedProperty("side", PropValue::scalar(3)));
    CHECK(static_cast<CubeRequest&>(*vm.selected()).side == 3.0f);

    vm.endEdit();
    int steps = 0;
    for (int i = 1; i <= 10; ++i) vm.setSelectedProperty("color", PropValue::color({i / 10.0f, 0, 0, 1}), true);
    vm.endEdit();
    vm.setSelectedProperty("color", PropValue::color({0, 1, 0, 1}), true);
    while (vm.canUndo() && vm.undoText().debugString().find("property.color") != std::string::npos) {
        vm.undo();
        ++steps;
    }
    CHECK(steps == 2);

    EditorViewModel vm2;
    CHECK(vm2.setSceneSetting("background", PropValue::color({0, 0, 0, 1})));
    CHECK(vm2.scene().settings().background == (Vec4{0, 0, 0, 1}));
    CHECK(vm2.dirty());
    vm2.undo();
    CHECK(vm2.scene().settings().background == SceneSettings{}.background);
    CHECK(!vm2.setSceneSetting("nope", PropValue::scalar(1)));
}

static void testVmDrag() {
    EditorViewModel vm;
    const int id = vm.createShape(RequestType::Cube, {0, 0, 0});
    OrbitCamera cam;
    cam.reset();
    cam.pitchDeg = 0;
    cam.distance = 20;
    const float W = 800, H = 600;

    const Ray r0 = cam.screenRay(W / 2, H / 2, W, H);
    CHECK(vm.beginDrag(r0, cam.forward()) && vm.dragging());

    vm.dragTo(cam.screenRay(W / 2 + 100, H / 2, W, H), 0);
    const Vec3 p1 = vm.selected()->coordinates;
    CHECK(p1.x > 0.5f && near(p1.y, 0, 1e-3f) && near(p1.z, 0, 1e-3f));
    const float worldPerPixel = 2.0f * 20.0f * std::tan(cam.fovYDeg * 3.14159265f / 360.0f) / H;
    CHECK(near(p1.x, 100 * worldPerPixel, 0.02f));

    vm.dragTo(cam.screenRay(W / 2 + 100, H / 2, W, H), 0);
    CHECK(near(vm.selected()->coordinates, p1, 1e-5f));

    vm.dragTo(cam.screenRay(W / 2 + 100, H / 2 - 50, W, H), 2);
    CHECK(near(vm.selected()->coordinates, p1, 1e-4f));
    vm.dragTo(cam.screenRay(W / 2 + 160, H / 2 - 120, W, H), 2);
    const Vec3 p2 = vm.selected()->coordinates;
    CHECK(near(p2.x, p1.x, 1e-4f) && near(p2.z, p1.z, 1e-4f) && p2.y > p1.y + 0.1f);

    vm.endDrag();
    CHECK(!vm.dragging());
    CHECK(vm.undoText().debugString().find("property.position") != std::string::npos);
    vm.undo();
    CHECK(vm.selected()->coordinates == (Vec3{0, 0, 0}));
    vm.undo();
    CHECK(vm.scene().size() == 0);
    (void)id;

    vm.redo();
    vm.redo();
    CHECK(vm.selected() != nullptr);
    const Vec3 restPos = vm.selected()->coordinates;
    CHECK(near(restPos, p2, 1e-5f));
    CHECK(vm.beginDrag(cam.screenRay(W / 2, H / 2, W, H), cam.forward()));
    vm.dragTo(cam.screenRay(W / 2 + 80, H / 2, W, H), 0);
    CHECK(vm.selected()->coordinates != restPos);
    vm.cancelDrag();
    CHECK(vm.selected()->coordinates == restPos && !vm.dragging());

    vm.undo();
    vm.redo();
    const std::string top = vm.undoText().debugString();
    CHECK(vm.beginDrag(cam.screenRay(W / 2, H / 2, W, H), cam.forward()));
    vm.endDrag();
    CHECK(vm.undoText().debugString() == top);

    vm.select(0);
    CHECK(!vm.beginDrag(cam.screenRay(W / 2, H / 2, W, H), cam.forward()));
    vm.dragTo(cam.screenRay(W / 2, H / 2, W, H), 0);
}

static void testVmDocument() {
    EditorViewModel vm;
    vm.createShape(RequestType::Cube, {1, 1, 1});
    vm.createShape(RequestType::Star2D);
    vm.setSceneSetting("background", PropValue::color({0.2f, 0.3f, 0.4f, 1}));
    CHECK(vm.dirty());

    const std::string text = vm.serialize();
    vm.markSaved("/tmp/a.json");
    CHECK(!vm.dirty() && vm.filePath() == "/tmp/a.json");
    vm.select(vm.scene().items()[0]->id());
    vm.setSelectedProperty("position", PropValue::vec3({9, 9, 9}));
    CHECK(vm.dirty());
    vm.undo();
    CHECK(!vm.dirty());

    EditorViewModel other;
    CHECK(other.load(text, "/tmp/b.json") == SceneSerializer::FileFormat::Json);
    CHECK(other.scene().size() == 2 && other.filePath() == "/tmp/b.json" && !other.dirty());
    CHECK(!other.canUndo());
    CHECK(other.scene().settings().background == (Vec4{0.2f, 0.3f, 0.4f, 1}));
    CHECK(other.serialize() == text);

    const std::string good = other.serialize();
    CHECK(throwsAny([&] { other.load("{ broken", "x.json"); }));
    CHECK(other.scene().size() == 2 && other.serialize() == good && other.filePath() == "/tmp/b.json");

    std::vector<RequestPtr> legacy = {std::make_shared<CubeRequest>(), std::make_shared<SphereRequest>()};
    const std::string csv = PrimitiveSerializer::toCsv(legacy);
    CHECK(other.load(csv, "/tmp/old.csv") == SceneSerializer::FileFormat::Csv);
    CHECK(other.scene().size() == 2 && other.filePath().empty() && other.dirty());

    EditorViewModel vm3;
    vm3.createShape(RequestType::Cube);
    CHECK(vm3.importContent(csv) == 2);
    CHECK(vm3.scene().size() == 3);
    vm3.undo();
    CHECK(vm3.scene().size() == 1);
    CHECK(vm3.importContent(PrimitiveSerializer::toCsv({})) == 0);

    vm3.newScene();
    CHECK(vm3.scene().size() == 0 && !vm3.canUndo() && !vm3.dirty() && vm3.filePath().empty());

    vm3.loadPerformanceScene();
    CHECK(vm3.scene().size() == 1900 && !vm3.canUndo());
}

static void testVmAnimation() {
    EditorViewModel vm;
    const int id = vm.createShape(RequestType::Cube);
    vm.setSelectedProperty("rotation", PropValue::vec3({10, 20, 30}));
    vm.setSelectedProperty("rotationSpeed", PropValue::vec3({1, 2, 3}));
    const Vec3 baseRotation = vm.selected()->rotation;

    CHECK(!vm.playing());
    vm.tick(1.0);
    CHECK(vm.animationFrames() == 0.0);

    vm.setPlaying(true);
    vm.tick(0.5);
    CHECK(near(static_cast<float>(vm.animationFrames()), 30.0f));
    CHECK(vm.selected()->rotation == baseRotation);
    CHECK(vm.scene().find(id)->rotation == (Vec3{10, 20, 30}));

    vm.setPlaying(false);
    vm.tick(5.0);
    CHECK(near(static_cast<float>(vm.animationFrames()), 30.0f));
    vm.resetAnimation();
    CHECK(vm.animationFrames() == 0.0);
}

static void testVmSelectionTracking() {
    EditorViewModel vm;
    const int a = vm.createShape(RequestType::Cube);
    vm.select(a);
    vm.newScene();
    CHECK(vm.selectedId() == 0);
    const int b = vm.createShape(RequestType::Cube);
    vm.scene().remove(b);
    CHECK(vm.selectedId() == 0);
}

int main() {
    run("requests: defaults", testDefaults);
    run("requests: property descriptions", testPropertyDescriptions);
    run("requests: setProperty", testSetProperty);
    run("requests: geometry key", testGeometryKey);
    run("scene: events", testSceneEvents);
    run("scene: settings", testSceneSettings);
    run("undo stack", testUndoStack);
    run("json", testJson);
    run("scene json format", testSceneJson);
    run("legacy import", testLegacyImport);
    run("orbit camera and rays", testCamera);
    run("editor: create/delete/undo", testVmCreateDeleteUndo);
    run("editor: properties and merge", testVmProperties);
    run("editor: dragging", testVmDrag);
    run("editor: documents", testVmDocument);
    run("editor: animation", testVmAnimation);
    run("editor: selection tracking", testVmSelectionTracking);

    std::printf("\n%d checks, %d failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}