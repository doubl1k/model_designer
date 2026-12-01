# 3D Constructor — редактор сцены на C++ / Qt 6 / QML

Порт курсового проекта `ve_course` (C#, WPF, OpenTK), доработанный до редактора: сцена встроена в
окно, фигуры выбираются и двигаются мышью, свойства правятся в панели справа, есть отмена/повтор
и версионированный JSON-формат. Подробности — в `docs/DOCUMENTATION.pdf` (или `.md`).

## Сборка

Нужны Qt 6.5+ (Core, Gui, Qml, Quick, QuickControls2, OpenGL, Quick Dialogs), CMake 3.21+,
компилятор C++17 и драйвер с OpenGL 3.3 (или 3.0 с GLSL 130).

```
cmake -S . -B build -DCMAKE_PREFIX_PATH="I:\C++\Qt\6.11.2\msvc2022_64"
cmake --build build
./build/ve_course
```

Тесты ядра (Qt не нужен):

```
cmake -S . -B build-tests -DVE_BUILD_APP=OFF -DVE_BUILD_TESTS=ON
cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
```

> Слой Qt/QML в среде разработки не компилировался (там нет Qt): ядро проверено тестами, а
> рендер, вьюпорт и QML выверены по документации и просмотрены независимо. Если первая сборка
> выдаст ошибку, пришлите её текст — исправление, как правило, в одну строку.

## Структура

| Каталог | Содержимое |
|---|---|
| `src/core` | ядро без Qt: фигуры и описания свойств, `Scene`, `UndoStack`, `EditorViewModel`, камера, JSON, сериализаторы, геометрия |
| `src/gl` | обёртки OpenGL, `SceneRenderer` (проходы сцены и ID-буфера, кэш геометрии) |
| `src/ui` | мост к QML: `SceneController`, модели списков, `SceneViewport` (`QQuickFramebufferObject`) |
| `qml` | интерфейс: главное окно, список объектов, динамическая панель свойств |
| `shaders` | GLSL: освещение с нормальной матрицей, плоская заливка (ID-проход, сетка) |
| `tests` | тесты ядра: `test_core.cpp` (геометрия, CSV/TXT), `test_editor.cpp` (сцена, undo, JSON, камера, перетаскивание) |

## Соответствие файлам C#-версии

| C# | C++ |
|---|---|
| `models/PrimitiveRequests/*` | `src/core/Requests.*` |
| `models/VertexesIndexes/*` | `src/core/Geometry.*` |
| `Services/FileIO/PrimitiveSerializer.cs` | `src/core/PrimitiveSerializer.*` (старые CSV/TXT), `SceneSerializer.*` (JSON) |
| `ViewModels/MainViewModel.cs` | `src/core/EditorViewModel.*` (логика), `src/ui/SceneController.*` (мост к QML) |
| `MainWindow.xaml(.cs)` | `qml/*.qml` |
| `Services/OpenTK/GLObjects/*` | `src/gl/BufferObject.*`, `ArrayObject.*` |
| `Services/OpenTK/Primetives/*` | `src/gl/GLPrimitive.*`, `GLPrimitives.*` |
| `Services/OpenTK/Shaders/*` | `src/gl/ShaderManager.*`, `shaders/*` (в ресурсах Qt) |
| `Services/OpenTK/CameraMovement/*` | `src/core/Camera.*` (орбитальная камера) |
| `Services/OpenTK/Windows/GLWindow.cs` | `src/ui/SceneViewport.*`, `src/gl/SceneRenderer.*` |

## Управление

ПКМ — вращение, СКМ — сдвиг, колесо — зум, ЛКМ — выбор и перетаскивание (X/Y/Z — по оси,
Esc — отмена), Del — удалить, F — к фигуре, Ctrl+Z / Ctrl+Shift+Z — отмена/повтор,
Ctrl+O/S — открыть/сохранить. Клик в пустое место — свойства сцены (фон, свет).

## Известные ограничения

* Нет гизмо со стрелками и ручками растяжения (масштаб задаётся числами).
* Выбирается одна фигура; маркер света мышью не выбирается.
* Справка (`Help/index.html`) из прежней версии не переносилась — её не было в архиве исходников.
