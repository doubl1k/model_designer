#pragma once

#include <string>
#include <vector>

#include "PrimitiveSerializer.h"
#include "Scene.h"

namespace SceneSerializer {

using PrimitiveSerializer::SerializerError;

constexpr int kCurrentVersion = 1;

enum class FileFormat { Json, Csv, Txt };

struct SceneData {
    SceneSettings settings;
    std::vector<RequestPtr> items;
};

std::string toJson(const Scene& scene);
SceneData fromJson(const std::string& content);

FileFormat detectFormat(const std::string& content);
SceneData fromAny(const std::string& content);

}  // namespace SceneSerializer
