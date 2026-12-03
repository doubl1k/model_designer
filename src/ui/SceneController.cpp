#include "SceneController.h"

#include <exception>

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include "ConfigManager.h"
#include "LanguageManager.h"
#include "PropConvert.h"

namespace {

QString describe(const std::exception& e) {
    if (const auto* localized = dynamic_cast<const LocalizedError*>(&e)) return translations::format(localized->message());
    return QString::fromUtf8(e.what());
}

}  // namespace

SceneController::SceneController(QObject* parent)
    : QObject(parent), propertyModel_(&vm_), objectModel_(&vm_.scene()) {
    vm_.setListener([this](unsigned flags) { onEditorChanged(flags); });
    sceneToken_ = vm_.scene().addListener([this](const SceneEvent& e) { onSceneEvent(e); });

    applyAnimationConfig();
    connect(ConfigManager::instance(), &ConfigManager::configChanged, this, &SceneController::applyAnimationConfig);
    animationTimer_.setTimerType(Qt::PreciseTimer);
    connect(&animationTimer_, &QTimer::timeout, this, &SceneController::onAnimationTick);
    connect(LanguageManager::instance(), &LanguageManager::languageChanged, this, &SceneController::retranslate);
}

SceneController::~SceneController() { vm_.scene().removeListener(sceneToken_); }

QString SceneController::selectionTitle() const {
    if (const RequestPtr r = vm_.selected())
        return QString::fromStdString(r->name) + QStringLiteral(" (") + translations::text(requestTypeKey(r->type())) +
               QLatin1Char(')');
    return tr("Scene properties");
}

QString SceneController::windowTitle() const {
    QString name = vm_.filePath().empty() ? tr("Untitled")
                                          : QFileInfo(QString::fromStdString(vm_.filePath())).fileName();
    if (vm_.dirty()) name += QLatin1Char('*');
    return tr("%1 — 3D Constructor").arg(name);
}

QStringList SceneController::shapeTitles() const {
    QStringList titles;
    for (RequestType t : allRequestTypes()) titles << translations::text(requestTypeKey(t));
    return titles;
}

void SceneController::applyAnimationConfig() {
    const int fps = ConfigManager::instance()->snapshot()->animation.fps;
    animationTimer_.setInterval(1000 / (fps > 0 ? fps : 60));
}

void SceneController::retranslate() {
    propertyModel_.refreshLabels();
    objectModel_.refreshTypeTitles();
    emit shapeTitlesChanged();
    emit selectionTitleChanged();
    emit historyChanged();
    emit documentChanged();
}


void SceneController::onEditorChanged(unsigned flags) {
    if (flags & kChangeSelection) {
        propertyModel_.rebuild();
        emit selectionChanged();
        emit selectionTitleChanged();
        emit viewChanged();
    }
    if (flags & kChangeHistory) emit historyChanged();
    if (flags & kChangeDocument) emit documentChanged();
    if (flags & kChangePlayback) {
        if (vm_.playing()) {
            animationClock_.start();
            animationTimer_.start();
        } else {
            animationTimer_.stop();
        }
        emit playbackChanged();
        emit viewChanged();
    }
}

void SceneController::onSceneEvent(const SceneEvent& event) {
    objectModel_.onSceneEvent(event);

    switch (event.kind) {
        case SceneEvent::Kind::Changed:
            if (event.id == vm_.selectedId()) {
                propertyModel_.refreshValues();
                if (event.key == "name") emit selectionTitleChanged();
            }
            break;
        case SceneEvent::Kind::Settings:
            if (vm_.selectedId() == 0) propertyModel_.refreshValues();
            break;
        case SceneEvent::Kind::Reset:
            propertyModel_.rebuild();
            emit objectCountChanged();
            emit selectionTitleChanged();
            break;
        case SceneEvent::Kind::Added:
        case SceneEvent::Kind::Removed:
            emit objectCountChanged();
            break;
    }
    emit viewChanged();
}

void SceneController::onAnimationTick() {
    const double dt = animationClock_.restart() / 1000.0;
    vm_.tick(dt);
    emit viewChanged();
}

bool SceneController::readFile(const QUrl& url, QString& path, std::string& content) {
    path = url.isLocalFile() ? url.toLocalFile() : url.toString();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(tr("Failed to open file:\n%1\n%2").arg(path, file.errorString()));
        return false;
    }
    const QByteArray bytes = file.readAll();
    content.assign(bytes.constData(), static_cast<std::size_t>(bytes.size()));
    return true;
}

void SceneController::newScene() { vm_.newScene(); }

bool SceneController::openFile(const QUrl& url) {
    QString path;
    std::string content;
    if (!readFile(url, path, content)) return false;
    try {
        vm_.load(content, path.toStdString());
    } catch (const std::exception& e) {
        emit errorOccurred(tr("Failed to read scene:\n%1\n\n%2").arg(path, describe(e)));
        return false;
    }
    ConfigManager::instance()->rememberFile(path);
    return true;
}

bool SceneController::importFile(const QUrl& url) {
    QString path;
    std::string content;
    if (!readFile(url, path, content)) return false;
    try {
        vm_.importContent(content);
    } catch (const std::exception& e) {
        emit errorOccurred(tr("Failed to import shapes:\n%1\n\n%2").arg(path, describe(e)));
        return false;
    }
    return true;
}

bool SceneController::saveFile() {
    if (vm_.filePath().empty()) return false;
    return saveFileAs(QUrl::fromLocalFile(QString::fromStdString(vm_.filePath())));
}

bool SceneController::saveFileAs(const QUrl& url) {
    QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
    if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".json");

    const std::string text = vm_.serialize();
    QSaveFile file(path);  // запись во временный файл и переименование: старый файл не пропадёт при сбое
    if (!file.open(QIODevice::WriteOnly) ||
        file.write(text.data(), static_cast<qint64>(text.size())) != static_cast<qint64>(text.size()) ||
        !file.commit()) {
        emit errorOccurred(tr("Failed to save file:\n%1\n%2").arg(path, file.errorString()));
        return false;
    }
    vm_.markSaved(path.toStdString());
    ConfigManager::instance()->rememberFile(path);
    return true;
}

void SceneController::loadPerformanceScene() { vm_.loadPerformanceScene(); }

// ================================== правка ==================================

void SceneController::addShape(int typeIndex) {
    const auto& types = allRequestTypes();
    if (typeIndex < 0 || typeIndex >= static_cast<int>(types.size())) return;
    vm_.createShape(types[static_cast<std::size_t>(typeIndex)], Vec3{spawnPoint_.x(), spawnPoint_.y(), spawnPoint_.z()});
}

void SceneController::deleteSelected() { vm_.deleteSelected(); }

void SceneController::select(int id) { vm_.select(id); }

void SceneController::setValue(const QString& key, const QVariant& value, bool merge) {
    PropertyDesc desc;
    PropValue current;
    if (!propertyModel_.lookup(key, desc, current)) return;

    PropValue next;
    if (!propconvert::fromVariant(value, desc.kind, current, next)) {
        propertyModel_.refreshValues();
        return;
    }
    if (vm_.selectedId() != 0) vm_.setSelectedProperty(desc.key, next, merge);
    else vm_.setSceneSetting(desc.key, next, merge);

    propertyModel_.refreshValues();
}
