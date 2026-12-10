# Сборка установщика (Windows)

Приложение: 3D Constructor (C++17 / Qt 6.5+ / QML / OpenGL). Серверной части нет, поэтому весь дистрибутив — один клиент.

## Что нужно на машине сборки
Visual Studio (среда разработки) **не нужна**.
1. Компилятор C++17: MinGW (ставится вместе с Qt) или MSVC Build Tools
2. CMake 3.21+ и Ninja (в установщике Qt: Tools → CMake, Ninja)
3. Qt 6.5+ **под тот же компилятор** (`mingw_64` или `msvc2019_64`), с модулями Qt Quick, Quick Controls 2, Quick Dialogs, OpenGL, Linguist Tools
4. [Inno Setup 6](https://jrsoftware.org/isinfo.php)
5. Для подписи — по желанию Windows SDK (`signtool.exe`); без него скрипт подписывает средствами PowerShell

## Сборка одной командой
```powershell
cd packaging\windows
.\build-installer.ps1 -QtDir C:\Qt\6.7.2\mingw_64
```
Запускать из PowerShell, где в `PATH` есть компилятор, CMake и Ninja (для MinGW: `C:\Qt\Tools\mingw1310_64\bin`, `C:\Qt\Tools\CMake_64\bin`, `C:\Qt\Tools\Ninja`; версии у вас могут отличаться).
Результат: `dist\installer\3DConstructor-Setup-1.0.0.exe`.

Что делает скрипт: Release-сборка → `cmake --install` в `dist\ve_course` (exe + `config\`) → `windeployqt` (Qt DLL, плагины, QML-модули, runtime VC++) → [подпись exe] → Inno Setup → [подпись установщика] → SHA-256.

## Что в проекте изменено
| Файл | Зачем |
|---|---|
| `CMakeLists.txt` | `project(... VERSION 1.0.0)` — единственный источник версии; `install()` для exe и `config/`; `version.rc` с версией в свойствах exe; макрос `VE_VERSION` |
| `src/main.cpp` | `app.setApplicationVersion(VE_VERSION)` |
| `packaging/windows/version.rc.in` | ресурс версии (ПКМ на exe → Подробно) |
| `packaging/windows/ve_course.iss` | сценарий установщика |
| `packaging/windows/build-installer.ps1` | вся цепочка сборки |
| `packaging/windows/new-test-certificate.ps1` | тестовый сертификат подписи |

## Соответствие целям лабораторной
**1. Принципы работы установщика.** Inno Setup копирует файлы в `{app}`, создаёт ярлыки (меню «Пуск» и рабочий стол), регистрирует программу и деинсталлятор в «Установка и удаление программ», при удалении спрашивает про пользовательские настройки. Права админа не нужны: `PrivilegesRequired=lowest` ставит в `%LOCALAPPDATA%\Programs`, а в диалоге можно выбрать установку для всех (Program Files). Постоянный `AppId` — новая версия обновляет старую поверх.
Ассоциацию файлов не делал намеренно: сцены — это `.json`, а приложение не принимает путь к файлу в аргументах командной строки (там разбор своих опций `--profile`, `--config`).

**2. Зависимости (автономная работа).** Модель «self-contained»: рядом с exe лежат только нужные Qt DLL, плагины платформы/графики, QML-модули Controls/Layouts/Dialogs (`--qmldir qml` заставляет `windeployqt` просканировать импорты) и runtime VC++ (`--compiler-runtime`) — отдельно ставить ничего не надо. Шейдеры, переводы и `QML` вшиты в exe как ресурсы. `config\` лежит рядом с exe (так программа его ищет, `applicationDirPath()/config`), в Program Files его только читают; изменяемые пользовательские настройки пишутся в `%LOCALAPPDATA%\VE\3D Constructor\config.json`, поэтому прав админа в работе не нужно.
Системное требование — видеодрайвер с OpenGL 3.3 (задано в `main.cpp`); Windows 10+.

**3. Подпись и версии.**
- Версия: меняете `VERSION` в `CMakeLists.txt` → она автоматически попадает в имя установщика, мастер установки, «Программы и компоненты», свойства exe и `QCoreApplication::applicationVersion()`. Схема SemVer: MAJOR.MINOR.PATCH.
- Подпись: см. ниже.

## Подпись кода
Для лабы — самоподписанный сертификат (в продакшене — сертификат от ЦС: DigiCert, Sectigo, либо облачная подпись Azure Trusted Signing).
```powershell
.\new-test-certificate.ps1 -Password 'pwd'            # создаёт cert\ve-codesign.pfx
.\build-installer.ps1 -QtDir C:\Qt\6.7.2\msvc2019_64 -Sign -PfxPassword 'pwd'
```
Проверка: ПКМ на `Setup.exe` → Свойства → «Цифровые подписи», или
`signtool verify /pa /v dist\installer\3DConstructor-Setup-1.0.0.exe`.

Для демонстрации в отчёте удобно сравнить два случая: (а) без подписи — SmartScreen пишет «Неизвестный издатель»; (б) подписано самоподписанным сертификатом, который вы добавили в доверенные командой `-Trust` — издатель показан, цепочка валидна; изменённый после подписи файл (допишите байт) — подпись недействительна. На чужих компьютерах самоподписанный сертификат не будет доверенным, и SmartScreen репутацию получает только со временем/от EV-подписи.
Файл `.pfx` — закрытый ключ, не коммитьте (добавлен в `.gitignore`).

## Проверка результата (для отчёта)
1. Установить на чистую ВМ/Windows Sandbox без Qt и VS: запускается ли, есть ли ярлыки, запись в «Программы и компоненты».
2. Запустить, поменять настройки → проверить появление `%LOCALAPPDATA%\VE\3D Constructor\config.json`.
3. Собрать версию 1.0.1, поставить поверх 1.0.0 — должно обновиться, а не появиться второй копии.
4. Удалить через «Программы и компоненты»: папка программы исчезла, ярлыки убраны, спрашивается про настройки.
5. Тихая установка: `3DConstructor-Setup-1.0.0.exe /VERYSILENT /SUPPRESSMSGBOXES`.

## Важно
В этой среде нет Windows и Qt, поэтому **сборку я не запускал**; скрипты и CMake-правки написаны по документации CMake/Qt/Inno Setup. Слой Qt в документации проекта тоже помечен как непроверенный компиляцией. Если `windeployqt` что-то не доложит (признак — окно не открывается на чистой машине, ошибка про QML-модуль или стиль Fusion), запустите exe в `dist\ve_course` с переменной `QT_DEBUG_PLUGINS=1` / `QML_IMPORT_TRACE=1` и добавьте недостающее.

## Обновление из программы
Меню «Справка → Проверить обновления…» и автопроверка через 4 секунды после запуска (параметр `updates.autoCheck`, флажок в настройках; в профилях `development` и `testing` выключена).

Порядок работы (`src/ui/UpdateManager.cpp`):
1. Запрос `https://api.github.com/repos/doubl1k/model_designer/releases/latest` (репозиторий задаётся при сборке: `-DVE_UPDATE_REPO=owner/name`).
2. Числовое сравнение версий (`1.10.0` новее `1.9.0`), предварительные и черновые релизы пропускаются.
3. Загрузка `SHA256SUMS.txt` и `3DConstructor-Setup-<версия>.exe` только с адреса релизов этого репозитория, размер ограничен.
4. Сверка SHA-256. Несовпадение: файл удаляется, пользователь видит ошибку.
5. Проверка подписи Authenticode и отпечатка сертификата, который вшит в программу при сборке с `-Sign`. Чужая или повреждённая подпись: файл удаляется.
6. Кнопка «Установить и перезапустить»: если сцена не сохранена, программа спрашивает о сохранении, затем запускает установщик с ключами `/SILENT /CLOSEAPPLICATIONS`; он ставит новую версию поверх и запускает её снова.

Если программа собрана без `-Sign`, отпечаток не задан и проверяется только SHA-256 (в журнале будет предупреждение). Для реальных пользователей собирайте только с подписью.

Тесты: `tests/test_update_manager.cpp` (версии, разбор релиза, контрольные суммы, правила подписи, загрузка с локального сервера, подмена файла, отсутствие сети). Запуск: `cmake -S . -B build-tests -DVE_BUILD_TESTS=ON`, цель `ve_update_tests`.

## Выпуск релиза по тегу (GitHub Actions)
Файл `.github/workflows/release.yml` запускается при отправке тега `v*`.

Один раз:
1. `.\new-test-certificate.ps1 -Password 'пароль'` в `packaging\windows`.
2. В репозитории: Settings → Secrets and variables → Actions → два секрета: `SIGN_PFX_BASE64` (результат `[Convert]::ToBase64String([IO.File]::ReadAllBytes("cert\ve-codesign.pfx"))`) и `SIGN_PFX_PASSWORD`.

Каждый релиз:
1. Поднять `VERSION` в `CMakeLists.txt` (например, `1.0.1`) и закоммитить.
2. `git tag v1.0.1`, `git push origin v1.0.1`.
3. Во вкладке Actions дождаться workflow `release`; в Releases появятся `3DConstructor-Setup-1.0.1.exe`, `3DConstructor-Portable-1.0.1.exe` (самораспаковывающийся архив 7-Zip) и `SHA256SUMS.txt`.

Если тег не совпадает с версией в `CMakeLists.txt`, workflow останавливается. Каталог `packaging/` должен быть в git (его нельзя держать в `.gitignore`).

Локально те же файлы собирает `build-installer.ps1` (дополнительно `-RequirePortable`, если нужен архив обязательно).
