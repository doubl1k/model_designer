cmake_minimum_required(VERSION 3.21)
project(ve_course_qt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /W3)   # исходники в UTF-8
else()
    add_compile_options(-Wall -Wextra)
endif()

#ядро
add_library(ve_core STATIC
    src/core/Vec.h
    src/core/VecMath.h
    src/core/Message.h             src/core/Message.cpp
    src/core/Requests.h            src/core/Requests.cpp
    src/core/Geometry.h            src/core/Geometry.cpp
    src/core/PrimitiveSerializer.h src/core/PrimitiveSerializer.cpp
    src/core/Json.h                src/core/Json.cpp
    src/core/Scene.h               src/core/Scene.cpp
    src/core/Undo.h                src/core/Undo.cpp
    src/core/Camera.h              src/core/Camera.cpp
    src/core/SceneSerializer.h     src/core/SceneSerializer.cpp
    src/core/SampleScenes.h        src/core/SampleScenes.cpp
    src/core/EditorViewModel.h     src/core/EditorViewModel.cpp
)
target_include_directories(ve_core PUBLIC src/core)

# тесты ядра (cmake -DVE_BUILD_APP=OFF -DVE_BUILD_TESTS=ON)
option(VE_BUILD_TESTS "Build core unit tests" OFF)
if(VE_BUILD_TESTS)
    enable_testing()
    add_executable(ve_core_tests tests/test_core.cpp)
    target_link_libraries(ve_core_tests PRIVATE ve_core)
    add_test(NAME core COMMAND ve_core_tests)

    add_executable(ve_editor_tests tests/test_editor.cpp)
    target_link_libraries(ve_editor_tests PRIVATE ve_core)
    add_test(NAME editor COMMAND ve_editor_tests)
endif()

# приложение (Qt 6.5+, QML)
option(VE_BUILD_APP "Build the Qt application" ON)
if(VE_BUILD_APP)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 OpenGL LinguistTools)

    qt_standard_project_setup(REQUIRES 6.5)

    qt_add_executable(ve_course
        src/main.cpp
        src/gl/GLObject.h
        src/gl/BufferObject.h   src/gl/BufferObject.cpp
        src/gl/ArrayObject.h    src/gl/ArrayObject.cpp
        src/gl/ShaderManager.h  src/gl/ShaderManager.cpp
        src/gl/GLPrimitive.h    src/gl/GLPrimitive.cpp
        src/gl/GLPrimitives.h   src/gl/GLPrimitives.cpp
        src/gl/SceneRenderer.h  src/gl/SceneRenderer.cpp
    )

    qt_add_qml_module(ve_course
        URI VE
        VERSION 1.0
        SOURCES
            src/ui/SceneController.h  src/ui/SceneController.cpp
            src/ui/PropertyModel.h    src/ui/PropertyModel.cpp
            src/ui/ObjectModel.h      src/ui/ObjectModel.cpp
            src/ui/SceneViewport.h    src/ui/SceneViewport.cpp
            src/ui/LanguageManager.h  src/ui/LanguageManager.cpp
            src/ui/Translations.h     src/ui/Translations.cpp
        QML_FILES
            qml/Main.qml
            qml/NumberField.qml
            qml/VectorField.qml
            qml/PropertyDelegate.qml
            qml/PropertyPanel.qml
            qml/ObjectList.qml
            qml/ErrorDialog.qml
    )

    qt_add_resources(ve_course shaders
        PREFIX /shaders
        BASE shaders
        FILES
            shaders/NormalVertexShader.vert
            shaders/NormalFragmentShader.frag
            shaders/FlatFragmentShader.frag
    )

    qt_add_translations(ve_course
        TS_FILES
            translations/ve_ru.ts
        RESOURCE_PREFIX /i18n
    )

    target_include_directories(ve_course PRIVATE
        src
        src/ui
        src/gl
    )
    target_link_libraries(ve_course PRIVATE ve_core
        Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::OpenGL)

    if(WIN32)
        set_target_properties(ve_course PROPERTIES WIN32_EXECUTABLE ON)
    endif()
endif()