#pragma once

#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QTranslator>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class LanguageManager : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QVariantList languages READ languages CONSTANT)

public:
    static LanguageManager* instance();
    static LanguageManager* create(QQmlEngine* engine, QJSEngine* jsEngine);

    QString language() const { return language_; }
    void setLanguage(const QString& code);
    QVariantList languages() const;

    void loadInitialLanguage();
    void applyFromConfig();

signals:
    void languageChanged();

private:
    explicit LanguageManager(QObject* parent = nullptr);

    QStringList availableCodes() const;
    QString detectSystemLanguage() const;
    void apply(const QString& code);

    QTranslator translator_;
    QString language_;
    QPointer<QQmlEngine> engine_;
};
