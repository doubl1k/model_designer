#include "LanguageManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QLocale>
#include <QVariantMap>

#include "ConfigManager.h"
#include "Translations.h"
#include "core/Requests.h"

namespace {

constexpr QLatin1String kSourceLanguage("en");

QString displayName(const QString& code) {
    if (code == kSourceLanguage) return QStringLiteral("English");
    const QString name = QLocale(code).nativeLanguageName();
    if (name.isEmpty()) return code;
    return name.left(1).toUpper() + name.mid(1);
}

}  // namespace

LanguageManager::LanguageManager(QObject* parent) : QObject(parent), language_(kSourceLanguage) {
    setDefaultNameResolver([](const std::string& key) { return translations::text(key).toStdString(); });
    connect(ConfigManager::instance(), &ConfigManager::configChanged, this, &LanguageManager::applyFromConfig);
}

LanguageManager* LanguageManager::instance() {
    static LanguageManager* manager = new LanguageManager(QCoreApplication::instance());
    return manager;
}

LanguageManager* LanguageManager::create(QQmlEngine* engine, QJSEngine*) {
    LanguageManager* manager = instance();
    manager->engine_ = engine;
    QJSEngine::setObjectOwnership(manager, QJSEngine::CppOwnership);
    return manager;
}

QStringList LanguageManager::availableCodes() const {
    QStringList codes{QString(kSourceLanguage)};
    const QStringList files = QDir(QStringLiteral(":/i18n")).entryList({QStringLiteral("ve_*.qm")}, QDir::Files, QDir::Name);
    for (const QString& file : files) codes << file.mid(3, file.size() - 6);  // "ve_<код>.qm"
    return codes;
}

QString LanguageManager::detectSystemLanguage() const {
    const QStringList codes = availableCodes();
    for (const QString& ui : QLocale::system().uiLanguages()) {
        const QString full = QString(ui).replace(QLatin1Char('-'), QLatin1Char('_'));
        if (codes.contains(full)) return full;
        const QString base = full.section(QLatin1Char('_'), 0, 0);
        if (codes.contains(base)) return base;
    }
    return QString(kSourceLanguage);
}

QVariantList LanguageManager::languages() const {
    QVariantList list;
    for (const QString& code : availableCodes()) {
        QVariantMap entry;
        entry.insert(QStringLiteral("code"), code);
        entry.insert(QStringLiteral("name"), displayName(code));
        list.append(entry);
    }
    return list;
}

void LanguageManager::apply(const QString& code) {
    QCoreApplication::removeTranslator(&translator_);
    language_ = QString(kSourceLanguage);
    if (code == kSourceLanguage) return;
    if (translator_.load(QStringLiteral(":/i18n/ve_%1.qm").arg(code))) {
        QCoreApplication::installTranslator(&translator_);
        language_ = code;
    }
}

void LanguageManager::loadInitialLanguage() {
    const QString configured = ConfigManager::instance()->language();
    apply(availableCodes().contains(configured) ? configured : detectSystemLanguage());
}

void LanguageManager::applyFromConfig() {
    const QString configured = ConfigManager::instance()->language();
    const QString target = availableCodes().contains(configured) ? configured : detectSystemLanguage();
    if (target == language_) return;
    apply(target);
    if (engine_) engine_->retranslate();
    emit languageChanged();
}

void LanguageManager::setLanguage(const QString& code) {
    const QString target = availableCodes().contains(code) ? code : QString(kSourceLanguage);
    if (target == language_ && ConfigManager::instance()->language() == target) return;
    ConfigManager::instance()->setLanguage(target);
    applyFromConfig();
}
