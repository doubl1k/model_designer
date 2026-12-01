#pragma once

#include <string>
#include <unordered_map>

#include <QGenericMatrix>
#include <QMatrix4x4>
#include <QOpenGLShaderProgram>
#include <QString>
#include <QVector3D>
#include <QVector4D>

class ShaderManager {
public:
    ShaderManager(const QString& vertexShaderFile, const QString& fragmentShaderFile);

    void activateProgram() { program_.bind(); }
    void deactivateProgram() { program_.release(); }

    int attribLocation(const char* name) { return program_.attributeLocation(name); }

    void setUniform1(const char* name, float value);
    void setUniform3(const char* name, const QVector3D& value);
    void setUniform4(const char* name, const QVector4D& value);
    void setUniformMatrix3(const char* name, const QMatrix3x3& value);
    void setUniformMatrix4(const char* name, const QMatrix4x4& value);

private:
    int uniformLocation(const char* name);

    QOpenGLShaderProgram program_;
    std::unordered_map<std::string, int> uniformCache_;
};
