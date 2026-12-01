#include "SceneSerializer.h"

#include "Json.h"

namespace SceneSerializer {

namespace {

const char* const kFormatName = "ve-scene";

json::Value toJsonValue(const PropValue& v, PropKind kind) {
    switch (kind) {
        case PropKind::Float: return json::Value::number(v.n[0]);
        case PropKind::Int: return json::Value::number(static_cast<double>(static_cast<long long>(v.n[0])));
        case PropKind::Bool: return json::Value::boolean(v.n[0] > 0.5f);
        case PropKind::Text: return json::Value::string(v.s);
        case PropKind::Vec3:
        case PropKind::Color: {
            json::Value arr = json::Value::array();
            const int count = kind == PropKind::Vec3 ? 3 : 4;
            for (int i = 0; i < count; ++i) arr.push(json::Value::number(v.n[i]));
            return arr;
        }
    }
    return {};
}

PropValue fromJsonValue(const json::Value& jv, const PropertyDesc& desc) {
    PropValue v;
    switch (desc.kind) {
        case PropKind::Float:
        case PropKind::Int: v.n[0] = static_cast<float>(jv.asNumber()); break;
        case PropKind::Bool: v.n[0] = jv.asBool() ? 1.0f : 0.0f; break;
        case PropKind::Text: v.s = jv.asString(); break;
        case PropKind::Vec3:
        case PropKind::Color: {
            if (!jv.isArray()) throw SerializerError(Message("scene.expectedNumberArray"));
            const std::size_t need = 3;  // для цвета альфа необязательна
            if (jv.size() < need) throw SerializerError(Message("scene.arrayTooShort"));
            for (std::size_t i = 0; i < jv.size() && i < 4; ++i) v.n[i] = static_cast<float>(jv.at(i).asNumber());
            if (desc.kind == PropKind::Color && jv.size() < 4) v.n[3] = 1.0f;
            if (desc.kind == PropKind::Vec3) v.n[3] = 0.0f;
            break;
        }
    }
    if (!sanitizeValue(v, desc)) throw SerializerError(Message("scene.invalidNumber"));
    return v;
}

json::Value writeRequest(const Request& request) {
    json::Value obj = json::Value::object();
    obj.set("type", json::Value::string(request.typeName()));

    json::Value shape = json::Value::object();
    for (const auto& desc : request.properties()) {
        PropValue v;
        if (!request.getProperty(desc.key, v)) continue;
        if (desc.group == "shape") shape.set(desc.key, toJsonValue(v, desc.kind));
        else obj.set(desc.key, toJsonValue(v, desc.kind));
    }
    obj.set("shape", std::move(shape));
    return obj;
}

RequestPtr readRequest(const json::Value& obj, std::size_t index) {
    const long long number = static_cast<long long>(index + 1);
    if (!obj.isObject()) throw SerializerError(Message("scene.objectNotObject").arg(number));

    const json::Value* typeValue = obj.find("type");
    if (!typeValue || !typeValue->isString()) throw SerializerError(Message("scene.objectNoType").arg(number));
    RequestType type;
    if (!requestTypeFromName(typeValue->asString(), type))
        throw SerializerError(Message("scene.objectUnknownType").arg(number).arg(typeValue->asString()));

    RequestPtr request = makeDefaultRequest(type);
    const json::Value* shape = obj.find("shape");
    for (const auto& desc : request->properties()) {
        const json::Value* source = desc.group == "shape" ? (shape ? shape->find(desc.key) : nullptr) : obj.find(desc.key);
        if (!source) continue;  // отсутствующее поле = значение по умолчанию
        try {
            request->setProperty(desc.key, fromJsonValue(*source, desc));
        } catch (const LocalizedError& e) {
            throw SerializerError(Message("scene.fieldError").arg(number).arg(desc.key).arg(e.message()));
        }
    }
    return request;
}

}  // namespace

std::string toJson(const Scene& scene) {
    json::Value root = json::Value::object();
    root.set("format", json::Value::string(kFormatName));
    root.set("version", json::Value::number(static_cast<double>(kCurrentVersion)));

    json::Value settings = json::Value::object();
    for (const auto& desc : sceneSettingsProperties()) {
        PropValue v;
        if (getSettingValue(scene.settings(), desc.key, v)) settings.set(desc.key, toJsonValue(v, desc.kind));
    }
    root.set("settings", std::move(settings));

    json::Value objects = json::Value::array();
    for (const auto& item : scene.items()) objects.push(writeRequest(*item));
    root.set("objects", std::move(objects));
    return json::stringify(root, true);
}

SceneData fromJson(const std::string& content) {
    json::Value root;
    try {
        root = json::parse(content);
    } catch (const json::JsonError& e) {
        throw SerializerError(e.message());
    }
    if (!root.isObject()) throw SerializerError(Message("scene.rootNotObject"));

    const json::Value* format = root.find("format");
    if (!format || !format->isString() || format->asString() != kFormatName)
        throw SerializerError(Message("scene.notSceneFile"));

    const json::Value* version = root.find("version");
    if (!version || !version->isNumber()) throw SerializerError(Message("scene.noVersion"));
    if (static_cast<int>(version->asNumber()) > kCurrentVersion)
        throw SerializerError(Message("scene.newerVersion").arg(static_cast<long long>(version->asNumber())));

    SceneData data;
    if (const json::Value* settings = root.find("settings")) {
        if (!settings->isObject()) throw SerializerError(Message("scene.settingsNotObject"));
        for (const auto& desc : sceneSettingsProperties()) {
            const json::Value* v = settings->find(desc.key);
            if (!v) continue;
            try {
                applySettingValue(data.settings, desc.key, fromJsonValue(*v, desc));
            } catch (const LocalizedError& e) {
                throw SerializerError(Message("scene.settingError").arg(desc.key).arg(e.message()));
            }
        }
    }

    if (const json::Value* objects = root.find("objects")) {
        if (!objects->isArray()) throw SerializerError(Message("scene.objectsNotArray"));
        for (std::size_t i = 0; i < objects->size(); ++i) data.items.push_back(readRequest(objects->at(i), i));
    }
    return data;
}

FileFormat detectFormat(const std::string& content) {
    std::size_t i = 0;
    if (content.compare(0, 3, "\xEF\xBB\xBF") == 0) i = 3;
    while (i < content.size() && (content[i] == ' ' || content[i] == '\t' || content[i] == '\r' || content[i] == '\n')) ++i;
    if (i < content.size() && content[i] == '{') return FileFormat::Json;
    if (content.compare(i, 5, "Type;") == 0) return FileFormat::Csv;
    return FileFormat::Txt;
}

SceneData fromAny(const std::string& content) {
    switch (detectFormat(content)) {
        case FileFormat::Json: return fromJson(content);
        case FileFormat::Csv: {
            SceneData data;
            data.items = PrimitiveSerializer::fromCsv(content);
            return data;
        }
        case FileFormat::Txt: {
            SceneData data;
            data.items.push_back(PrimitiveSerializer::fromText(content));
            return data;
        }
    }
    return {};
}

}  // namespace SceneSerializer
