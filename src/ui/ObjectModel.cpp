#include "ObjectModel.h"

#include "Translations.h"

int ObjectModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(scene_->size());
}

QVariant ObjectModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(scene_->size())) return {};
    const Request& r = *scene_->items()[static_cast<std::size_t>(index.row())];
    switch (role) {
        case IdRole: return r.id();
        case NameRole: return QString::fromStdString(r.name);
        case TypeRole: return translations::text(requestTypeKey(r.type()));
        default: return {};
    }
}

QHash<int, QByteArray> ObjectModel::roleNames() const {
    return {{IdRole, "objectId"}, {NameRole, "name"}, {TypeRole, "typeTitle"}};
}

void ObjectModel::refreshTypeTitles() {
    const int count = rowCount();
    if (count > 0) emit dataChanged(index(0), index(count - 1), {TypeRole});
}

void ObjectModel::onSceneEvent(const SceneEvent& event) {
    switch (event.kind) {
        case SceneEvent::Kind::Added:
        case SceneEvent::Kind::Removed:
        case SceneEvent::Kind::Reset:
            beginResetModel();
            endResetModel();
            break;
        case SceneEvent::Kind::Changed:
            if (event.key == "name") {
                const int row = scene_->indexOf(event.id);
                if (row >= 0) emit dataChanged(index(row), index(row), {NameRole});
            }
            break;
        case SceneEvent::Kind::Settings:
            break;
    }
}
