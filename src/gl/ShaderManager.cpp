#include "ShaderManager.h"

#include <stdexcept>

#include <QCoreApplication>
#include <QFile>
#include <QOpenGLContext>
#include <QSurfaceFormat>

namespace {

QByteArray versionHeader() {
    const QOpenGLContext* context = QOpenGLContext::currentContext();
    if (context) {
        const QSurfaceFormat format = context->format();
        if (format.majorVersion() * 10 + format.minorVersion() >= 33) return "#version 330 core\n";
    }
    return "#version 130\n";
}

QByteArray readShaderSource(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error(
            QCoreApplication::translate("ShaderManager", "Failed to open shader %1").arg(path).toStdString());
    return versionHeader() + file.readAll();
}

}  // namespace

ShaderManager::ShaderManager(const QString& vertexShaderFile, const QString& fragmentShaderFile) {
    if (!program_.addShaderFromSourceCode(QOpenGLShader::Vertex, readShaderSource(vertexShaderFile))) {
        throw std::runtime_error(QCoreApplication::translate("ShaderManager", "Failed to compile shader %1: %2")
                                     .arg(vertexShaderFile, program_.log())
                                     .toStdString());
    }
    if (!program_.addShaderFromSourceCode(QOpenGLShader::Fragment, readShaderSource(fragmentShaderFile))) {
        throw std::runtime_error(QCoreApplication::translate("ShaderManager", "Failed to compile shader %1: %2")
                                     .arg(fragmentShaderFile, program_.log())
                                     .toStdString());
    }

    program_.bindAttributeLocation("aPos", 0);
    program_.bindAttributeLocation("aNormal", 1);

    if (!program_.link()) {
        throw std::runtime_error(QCoreApplication::translate("ShaderManager", "Failed to link shader program: %1")
                                     .arg(program_.log())
                                     .toStdString());
    }
}

int ShaderManager::uniformLocation(const char* name) {
    const auto it = uniformCache_.find(name);
    if (it != uniformCache_.end()) return it->second;

    const int location = program_.uniformLocation(name);
    uniformCache_.emplace(name, location);
    return location;
}

void ShaderManager::setUniform1(const char* name, float value) {
    const int location = uniformLocation(name);
    if (location >= 0) program_.setUniformValue(location, value);
}

void ShaderManager::setUniformMatrix3(const char* name, const QMatrix3x3& value) {
    const int location = uniformLocation(name);
    if (location >= 0) program_.setUniformValue(location, value);
}

void ShaderManager::setUniform3(const char* name, const QVector3D& value) {
    const int location = uniformLocation(name);
    if (location >= 0) program_.setUniformValue(location, value);
}

void ShaderManager::setUniform4(const char* name, const QVector4D& value) {
    const int location = uniformLocation(name);
    if (location >= 0) program_.setUniformValue(location, value);
}

void ShaderManager::setUniformMatrix4(const char* name, const QMatrix4x4& value) {
    const int location = uniformLocation(name);
    if (location >= 0) program_.setUniformValue(location, value);
}
