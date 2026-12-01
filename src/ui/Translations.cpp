#include "Translations.h"

#include <QByteArray>
#include <QCoreApplication>
#include <QHash>

namespace {

struct Entry {
    const char* key;
    const char* source;
};

const Entry kEntries[] = {
    {"shape.cube", QT_TRANSLATE_NOOP("Core", "Cube")},
    {"shape.sphere", QT_TRANSLATE_NOOP("Core", "Sphere")},
    {"shape.cylinder", QT_TRANSLATE_NOOP("Core", "Cylinder")},
    {"shape.torus", QT_TRANSLATE_NOOP("Core", "Torus")},
    {"shape.star2d", QT_TRANSLATE_NOOP("Core", "Flat star")},

    {"property.name", QT_TRANSLATE_NOOP("Core", "Name")},
    {"property.position", QT_TRANSLATE_NOOP("Core", "Position")},
    {"property.rotation", QT_TRANSLATE_NOOP("Core", "Rotation (degrees)")},
    {"property.rotationSpeed", QT_TRANSLATE_NOOP("Core", "Rotation speed (°/frame)")},
    {"property.scale", QT_TRANSLATE_NOOP("Core", "Scale")},
    {"property.color", QT_TRANSLATE_NOOP("Core", "Color")},
    {"property.side", QT_TRANSLATE_NOOP("Core", "Side")},
    {"property.radius", QT_TRANSLATE_NOOP("Core", "Radius R")},
    {"property.height", QT_TRANSLATE_NOOP("Core", "Height H")},
    {"property.segments", QT_TRANSLATE_NOOP("Core", "Segments")},
    {"property.slices", QT_TRANSLATE_NOOP("Core", "Meridians")},
    {"property.stacks", QT_TRANSLATE_NOOP("Core", "Parallels")},
    {"property.majorRadius", QT_TRANSLATE_NOOP("Core", "Major radius R")},
    {"property.minorRadius", QT_TRANSLATE_NOOP("Core", "Minor radius r")},
    {"property.sides", QT_TRANSLATE_NOOP("Core", "Sides")},
    {"property.points", QT_TRANSLATE_NOOP("Core", "Points")},
    {"property.outerRadius", QT_TRANSLATE_NOOP("Core", "Outer radius R")},
    {"property.innerRadius", QT_TRANSLATE_NOOP("Core", "Inner radius r")},
    {"property.thickness", QT_TRANSLATE_NOOP("Core", "Thickness")},
    {"property.background", QT_TRANSLATE_NOOP("Core", "Background color")},
    {"property.lightPosition", QT_TRANSLATE_NOOP("Core", "Light source position")},
    {"property.lightColor", QT_TRANSLATE_NOOP("Core", "Light color")},
    {"property.ambientStrength", QT_TRANSLATE_NOOP("Core", "Ambient light")},
    {"property.specularStrength", QT_TRANSLATE_NOOP("Core", "Specular highlights")},
    {"property.showGrid", QT_TRANSLATE_NOOP("Core", "Show grid")},

    {"history.add", QT_TRANSLATE_NOOP("Core", "Add: %1")},
    {"history.import", QT_TRANSLATE_NOOP("Core", "Import shapes: %1")},
    {"history.remove", QT_TRANSLATE_NOOP("Core", "Delete: %1")},
    {"history.setProperty", QT_TRANSLATE_NOOP("Core", "Change: %1")},
    {"history.setSetting", QT_TRANSLATE_NOOP("Core", "Change scene: %1")},

    {"json.parseError", QT_TRANSLATE_NOOP("Core", "JSON, position %1: %2")},
    {"json.expectedBool", QT_TRANSLATE_NOOP("Core", "Expected a boolean value")},
    {"json.expectedNumber", QT_TRANSLATE_NOOP("Core", "Expected a number")},
    {"json.expectedString", QT_TRANSLATE_NOOP("Core", "Expected a string")},
    {"json.notArray", QT_TRANSLATE_NOOP("Core", "The value is not an array")},
    {"json.indexOutOfRange", QT_TRANSLATE_NOOP("Core", "Array index out of range")},
    {"json.notObject", QT_TRANSLATE_NOOP("Core", "The value is not an object")},
    {"json.trailingChars", QT_TRANSLATE_NOOP("Core", "extra characters after the value")},
    {"json.expectedChar", QT_TRANSLATE_NOOP("Core", "expected character '%1'")},
    {"json.tooDeep", QT_TRANSLATE_NOOP("Core", "nesting is too deep")},
    {"json.unexpectedChar", QT_TRANSLATE_NOOP("Core", "unexpected character")},
    {"json.expectedKey", QT_TRANSLATE_NOOP("Core", "expected a quoted key")},
    {"json.badNumber", QT_TRANSLATE_NOOP("Core", "invalid number")},
    {"json.truncatedEscape", QT_TRANSLATE_NOOP("Core", "truncated escape sequence")},
    {"json.badHexDigit", QT_TRANSLATE_NOOP("Core", "invalid hex digit")},
    {"json.unclosedString", QT_TRANSLATE_NOOP("Core", "unterminated string")},
    {"json.controlChar", QT_TRANSLATE_NOOP("Core", "control character in a string")},
    {"json.expectedLowSurrogate", QT_TRANSLATE_NOOP("Core", "expected the second half of a surrogate pair")},
    {"json.badSurrogate", QT_TRANSLATE_NOOP("Core", "invalid surrogate pair")},
    {"json.unknownEscape", QT_TRANSLATE_NOOP("Core", "unknown escape sequence")},

    {"parse.badNumber", QT_TRANSLATE_NOOP("Core", "Invalid number: '%1'")},
    {"parse.badInteger", QT_TRANSLATE_NOOP("Core", "Invalid integer: '%1'")},
    {"parse.expectedVec3", QT_TRANSLATE_NOOP("Core", "Expected 3 numbers separated by ';': '%1'")},
    {"parse.expectedVec4", QT_TRANSLATE_NOOP("Core", "Expected 4 numbers separated by ';': '%1'")},
    {"parse.missingField", QT_TRANSLATE_NOOP("Core", "Missing required field '%1'")},
    {"parse.unknownPrimitive", QT_TRANSLATE_NOOP("Core", "Unknown primitive type: %1")},
    {"parse.csvLine", QT_TRANSLATE_NOOP("Core", "Line %1: %2")},

    {"scene.expectedNumberArray", QT_TRANSLATE_NOOP("Core", "Expected an array of numbers")},
    {"scene.arrayTooShort", QT_TRANSLATE_NOOP("Core", "Too few numbers in the array")},
    {"scene.invalidNumber", QT_TRANSLATE_NOOP("Core", "Invalid number")},
    {"scene.objectNotObject", QT_TRANSLATE_NOOP("Core", "Shape #%1: expected an object")},
    {"scene.objectNoType", QT_TRANSLATE_NOOP("Core", "Shape #%1: missing field \"type\"")},
    {"scene.objectUnknownType", QT_TRANSLATE_NOOP("Core", "Shape #%1: unknown shape type '%2'")},
    {"scene.fieldError", QT_TRANSLATE_NOOP("Core", "Shape #%1, field '%2': %3")},
    {"scene.rootNotObject", QT_TRANSLATE_NOOP("Core", "The JSON root must be an object")},
    {"scene.notSceneFile", QT_TRANSLATE_NOOP("Core", "This is not a scene file (missing \"format\": \"ve-scene\")")},
    {"scene.noVersion", QT_TRANSLATE_NOOP("Core", "The file version is not specified")},
    {"scene.newerVersion",
     QT_TRANSLATE_NOOP("Core", "The file was created by a newer version of the program (format v%1)")},
    {"scene.settingsNotObject", QT_TRANSLATE_NOOP("Core", "The \"settings\" field must be an object")},
    {"scene.settingError", QT_TRANSLATE_NOOP("Core", "settings.%1: %2")},
    {"scene.objectsNotArray", QT_TRANSLATE_NOOP("Core", "The \"objects\" field must be an array")},
};

const QHash<QByteArray, const char*>& catalog() {
    static const QHash<QByteArray, const char*> table = [] {
        QHash<QByteArray, const char*> t;
        for (const Entry& e : kEntries) t.insert(QByteArray(e.key), e.source);
        return t;
    }();
    return table;
}

}  // namespace

namespace translations {

QString text(const std::string& key) {
    const auto it = catalog().constFind(QByteArray(key.data(), static_cast<qsizetype>(key.size())));
    if (it == catalog().constEnd()) {
        qWarning("No translation catalog entry for key '%s'", key.c_str());
        return QString::fromStdString(key);
    }
    return QCoreApplication::translate("Core", it.value());
}

QString format(const Message& message) {
    return QString::fromStdString(message.format([](const std::string& key) { return text(key).toStdString(); }));
}

}  // namespace translations
