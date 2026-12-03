#pragma once

#include <memory>

#include <QAbstractItemModel>
#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>

#include "ObjectModel.h"
#include "PropertyModel.h"
#include "Translations.h"
#include "core/EditorViewModel.h"

class SceneController : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(int selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(QString selectionTitle READ selectionTitle NOTIFY selectionTitleChanged)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString undoText READ undoText NOTIFY historyChanged)
    Q_PROPERTY(QString redoText READ redoText NOTIFY historyChanged)

    Q_PROPERTY(bool dirty READ dirty NOTIFY documentChanged)
    Q_PROPERTY(bool hasFilePath READ hasFilePath NOTIFY documentChanged)
    Q_PROPERTY(QString windowTitle READ windowTitle NOTIFY documentChanged)

    Q_PROPERTY(bool playing READ playing NOTIFY playbackChanged)
    Q_PROPERTY(int objectCount READ objectCount NOTIFY objectCountChanged)

    Q_PROPERTY(QAbstractItemModel* properties READ properties CONSTANT)
    Q_PROPERTY(QAbstractItemModel* objects READ objects CONSTANT)
    Q_PROPERTY(QStringList shapeTitles READ shapeTitles NOTIFY shapeTitlesChanged)

public:
    explicit SceneController(QObject* parent = nullptr);
    ~SceneController() override;

    EditorViewModel* viewModel() { return &vm_; }
    void setSpawnPoint(const QVector3D& p) { spawnPoint_ = p; }

    bool hasSelection() const { return vm_.selectedId() != 0; }
    int selectedId() const { return vm_.selectedId(); }
    QString selectionTitle() const;
    bool canUndo() const { return vm_.canUndo(); }
    bool canRedo() const { return vm_.canRedo(); }
    QString undoText() const { return translations::format(vm_.undoText()); }
    QString redoText() const { return translations::format(vm_.redoText()); }
    bool dirty() const { return vm_.dirty(); }
    bool hasFilePath() const { return !vm_.filePath().empty(); }
    QString windowTitle() const;
    bool playing() const { return vm_.playing(); }
    int objectCount() const { return static_cast<int>(vm_.scene().size()); }
    QAbstractItemModel* properties() { return &propertyModel_; }
    QAbstractItemModel* objects() { return &objectModel_; }
    QStringList shapeTitles() const;

public slots:
    void newScene();
    bool openFile(const QUrl& url);
    bool importFile(const QUrl& url);
    bool saveFile();
    bool saveFileAs(const QUrl& url);
    void loadPerformanceScene();

    void addShape(int typeIndex);
    void deleteSelected();
    void select(int id);

    void setValue(const QString& key, const QVariant& value, bool merge);
    void endEdit() { vm_.endEdit(); }
    void undo() { vm_.undo(); }
    void redo() { vm_.redo(); }

    void setPlaying(bool playing) { vm_.setPlaying(playing); }
    void resetAnimation() { vm_.resetAnimation(); }

signals:
    void selectionChanged();
    void selectionTitleChanged();
    void historyChanged();
    void documentChanged();
    void playbackChanged();
    void objectCountChanged();
    void shapeTitlesChanged();

    void viewChanged();
    void errorOccurred(const QString& message);

private:
    void onEditorChanged(unsigned flags);
    void onSceneEvent(const SceneEvent& event);
    void onAnimationTick();
    void retranslate();
    void applyAnimationConfig();
    bool readFile(const QUrl& url, QString& path, std::string& content);

    EditorViewModel vm_;
    PropertyModel propertyModel_;
    ObjectModel objectModel_;
    QTimer animationTimer_;
    QElapsedTimer animationClock_;
    QVector3D spawnPoint_;
    int sceneToken_ = 0;
};
