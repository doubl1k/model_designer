cmake_minimum_required(VERSION 3.21)
project(ve_course_qt VERSION 1.0.1 LANGUAGES CXX)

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
    src/core/Config.h              src/core/Config.cpp
    src/core/ConfigStore.h         src/core/ConfigStore.cpp
)
target_include_directories(ve_core PUBLIC src/core)

option(VE_BUILD_TOOLS "Build command-line tools" OFF)
if(VE_BUILD_TOOLS)
    add_executable(ve_scene_tool tools/ve_scene_tool.cpp)
    target_link_libraries(ve_scene_tool PRIVATE ve_core)
    target_compile_definitions(ve_scene_tool PRIVATE VE_TOOL_VERSION="${PROJECT_VERSION}")
endif()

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

    add_executable(ve_config_tests tests/test_config.cpp)
    target_link_libraries(ve_config_tests PRIVATE ve_core)
    add_test(NAME config COMMAND ve_config_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endif()

# приложение (Qt 6.5+, QML)
option(VE_BUILD_APP "Build the Qt application" ON)
if(VE_BUILD_APP)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 OpenGL Network LinguistTools)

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
            src/ui/ConfigManager.h    src/ui/ConfigManager.cpp
            src/ui/UpdateManager.h    src/ui/UpdateManager.cpp
        QML_FILES
            qml/Main.qml
            qml/NumberField.qml
            qml/VectorField.qml
            qml/PropertyDelegate.qml
            qml/PropertyPanel.qml
            qml/ObjectList.qml
            qml/ErrorDialog.qml
            qml/SettingsDialog.qml
            qml/UpdateDialog.qml
    )

    qt_add_resources(ve_course shaders
        PREFIX /shaders
        BASE shaders
        FILES
            shaders/NormalVertexShader.vert
            shaders/NormalFragmentShader.frag
            shaders/FlatFragmentShader.frag
    )

    qt_add_resources(ve_course config
        PREFIX /config
        BASE config
        FILES
            config/default.json
            config/profile.development.json
            config/profile.testing.json
            config/profile.production.json
    )
    add_custom_command(TARGET ve_course POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/config $<TARGET_FILE_DIR:ve_course>/config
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
        Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::OpenGL Qt6::Network)

    if(WIN32)
        set_target_properties(ve_course PROPERTIES WIN32_EXECUTABLE ON)

        enable_language(RC)
        set(VE_VERSION_COMMA "${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0")
        configure_file(packaging/windows/version.rc.in ${CMAKE_BINARY_DIR}/version.rc @ONLY)
        target_sources(ve_course PRIVATE ${CMAKE_BINARY_DIR}/version.rc)
    endif()

    # версия доступна в коде как VE_VERSION
    set(VE_UPDATE_REPO "doubl1k/model_designer" CACHE STRING "GitHub repository with releases (owner/name)")
    set(VE_UPDATE_SIGNER_THUMBPRINT "" CACHE STRING "Pinned code-signing certificate thumbprint(s)")
    target_compile_definitions(ve_course PRIVATE
        VE_VERSION="${PROJECT_VERSION}"
        VE_UPDATE_REPO="${VE_UPDATE_REPO}"
        VE_UPDATE_SIGNER_THUMBPRINT="${VE_UPDATE_SIGNER_THUMBPRINT}")

    install(TARGETS ve_course RUNTIME DESTINATION .)
    install(DIRECTORY ${CMAKE_SOURCE_DIR}/config DESTINATION .)

    if(MSVC)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
        include(InstallRequiredSystemLibraries)
    endif()

    if(VE_BUILD_TESTS)
        find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
        qt_add_executable(ve_config_manager_tests
            tests/test_config_manager.cpp
            src/ui/ConfigManager.h src/ui/ConfigManager.cpp
            src/ui/Translations.h  src/ui/Translations.cpp
        )
        target_include_directories(ve_config_manager_tests PRIVATE src src/ui)
        target_link_libraries(ve_config_manager_tests PRIVATE ve_core Qt6::Core Qt6::Qml Qt6::Test)
        add_test(NAME config_manager COMMAND ve_config_manager_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

        qt_add_executable(ve_update_tests
            tests/test_update_manager.cpp
            src/ui/UpdateManager.h src/ui/UpdateManager.cpp
        )
        target_include_directories(ve_update_tests PRIVATE src/ui)
        target_link_libraries(ve_update_tests PRIVATE Qt6::Core Qt6::Network Qt6::Qml Qt6::Test)
        add_test(NAME update_manager COMMAND ve_update_tests)
    endif()
endif()