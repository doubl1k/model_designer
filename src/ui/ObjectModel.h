#pragma once

#include <QAbstractListModel>

#include "core/Scene.h"

class ObjectModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles { IdRole = Qt::UserRole + 1, NameRole, TypeRole };

    explicit ObjectModel(const Scene* scene, QObject* parent = nullptr) : QAbstractListModel(parent), scene_(scene) {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void onSceneEvent(const SceneEvent& event);
    void refreshTypeTitles();
    Q_INVOKABLE int rowOfId(int id) const { return scene_->indexOf(id); }

private:
    const Scene* scene_;
};
