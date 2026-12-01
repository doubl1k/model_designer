#pragma once

#include <vector>

#include <QAbstractListModel>

#include "core/EditorViewModel.h"

class PropertyModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        KeyRole = Qt::UserRole + 1,
        LabelRole,
        KindRole,
        GroupRole,
        ValueRole,
        MinRole,
        MaxRole,
        StepRole
    };

    explicit PropertyModel(EditorViewModel* vm, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void rebuild();
    void refreshValues();
    void refreshLabels();

    bool lookup(const QString& key, PropertyDesc& desc, PropValue& value) const;

private:
    bool currentValue(const PropertyDesc& desc, PropValue& out) const;

    EditorViewModel* vm_;
    std::vector<PropertyDesc> rows_;
    int shownId_ = -1;
};
