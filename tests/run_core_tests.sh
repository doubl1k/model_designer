#!/bin/sh
set -e
cd "$(dirname "$0")/.."
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Icore tests/test_config.cpp core/Config.cpp core/ConfigStore.cpp \
    core/Json.cpp core/Message.cpp core/Requests.cpp core/Geometry.cpp core/PrimitiveSerializer.cpp \
    core/Camera.cpp core/Scene.cpp core/SceneSerializer.cpp core/SampleScenes.cpp -o build/test_config
./build/test_config "$@"
