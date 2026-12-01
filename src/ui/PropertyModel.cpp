#include "PropertyModel.h"

#include "PropConvert.h"
#include "Translations.h"

PropertyModel::PropertyModel(EditorViewModel* vm, QObject* parent) : QAbstractListModel(parent), vm_(vm) {
    rebuild();
}

int PropertyModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

bool PropertyModel::currentValue(const PropertyDesc& desc, PropValue& out) const {
    if (const RequestPtr selected = vm_->selected()) return selected->getProperty(desc.key, out);
    return getSettingValue(vm_->scene().settings(), desc.key, out);
}

QVariant PropertyModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(rows_.size())) return {};
    const PropertyDesc& d = rows_[static_cast<std::size_t>(index.row())];
    switch (role) {
        case KeyRole: return QString::fromStdString(d.key);
        case LabelRole: return translations::text(propertyLabelKey(d.key));
        case KindRole: return propconvert::kindName(d.kind);
        case GroupRole: return QString::fromStdString(d.group);
        case MinRole: return static_cast<double>(d.min);
        case MaxRole: return static_cast<double>(d.max);
        case StepRole: return static_cast<double>(d.step);
        case ValueRole: {
            PropValue v;
            if (!currentValue(d, v)) return {};
            return propconvert::toVariant(v, d.kind);
        }
        default: return {};
    }
}

QHash<int, QByteArray> PropertyModel::roleNames() const {
    return {{KeyRole, "key"},     {LabelRole, "label"}, {KindRole, "kind"}, {GroupRole, "group"},
            {ValueRole, "value"}, {MinRole, "minimum"}, {MaxRole, "maximum"}, {StepRole, "step"}};
}

void PropertyModel::rebuild() {
    beginResetModel();
    rows_.clear();
    if (const RequestPtr selected = vm_->selected()) {
        rows_ = selected->properties();
        shownId_ = selected->id();
    } else {
        rows_ = sceneSettingsProperties();
        shownId_ = 0;
    }
    endResetModel();
}

void PropertyModel::refreshValues() {
    if (rows_.empty()) return;
    emit dataChanged(index(0), index(static_cast<int>(rows_.size()) - 1), {ValueRole});
}

void PropertyModel::refreshLabels() {
    if (rows_.empty()) return;
    emit dataChanged(index(0), index(static_cast<int>(rows_.size()) - 1), {LabelRole});
}

bool PropertyModel::lookup(const QString& key, PropertyDesc& desc, PropValue& value) const {
    const std::string k = key.toStdString();
    for (const auto& d : rows_) {
        if (d.key != k) continue;
        desc = d;
        return currentValue(d, value);
    }
    return false;
}
