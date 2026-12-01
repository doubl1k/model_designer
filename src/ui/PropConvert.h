#pragma once

#include <QJSValue>
#include <QString>
#include <QVariant>
#include <QVariantList>

#include "core/Requests.h"

// Преобразование значений свойств ядра (PropValue) в значения QML и обратно.
namespace propconvert {

inline QString kindName(PropKind kind) {
    switch (kind) {
        case PropKind::Float: return QStringLiteral("float");
        case PropKind::Int: return QStringLiteral("int");
        case PropKind::Vec3: return QStringLiteral("vec3");
        case PropKind::Color: return QStringLiteral("color");
        case PropKind::Text: return QStringLiteral("text");
        case PropKind::Bool: return QStringLiteral("bool");
    }
    return QString();
}

// Float/Int -> double, Bool -> bool, Text -> строка, Vec3/Color -> список из 3 чисел
// (альфа-канал цвета в интерфейсе не редактируется).
inline QVariant toVariant(const PropValue& v, PropKind kind) {
    switch (kind) {
        case PropKind::Float:
        case PropKind::Int: return static_cast<double>(v.n[0]);
        case PropKind::Bool: return v.n[0] > 0.5f;
        case PropKind::Text: return QString::fromStdString(v.s);
        case PropKind::Vec3:
        case PropKind::Color: {
            QVariantList list;
            for (int i = 0; i < 3; ++i) list.append(static_cast<double>(v.n[i]));
            return list;
        }
    }
    return {};
}

// current - текущее значение (для сохранения альфы цвета). Возвращает false при неверном типе.
inline bool fromVariant(QVariant value, PropKind kind, const PropValue& current, PropValue& out) {
    if (value.metaType() == QMetaType::fromType<QJSValue>()) value = value.value<QJSValue>().toVariant();
    out = current;
    switch (kind) {
        case PropKind::Float:
        case PropKind::Int: {
            bool ok = false;
            const double d = value.toDouble(&ok);
            if (!ok) return false;
            out.n[0] = static_cast<float>(d);
            return true;
        }
        case PropKind::Bool:
            out.n[0] = value.toBool() ? 1.0f : 0.0f;
            return true;
        case PropKind::Text:
            out.s = value.toString().toStdString();
            return true;
        case PropKind::Vec3:
        case PropKind::Color: {
            const QVariantList list = value.toList();
            if (list.size() < 3) return false;
            for (int i = 0; i < 3; ++i) {
                bool ok = false;
                const double d = list.at(i).toDouble(&ok);
                if (!ok) return false;
                out.n[i] = static_cast<float>(d);
            }
            return true;
        }
    }
    return false;
}

}  // namespace propconvert
