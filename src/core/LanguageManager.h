#pragma once

#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class AppSettings;
class QJSEngine;
class QQmlEngine;
class QTranslator;

class LanguageManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString effectiveLanguage READ effectiveLanguage NOTIFY languageChanged)

public:
    LanguageManager(AppSettings *settings, QQmlEngine *engine, QObject *parent = nullptr);
    ~LanguageManager() override;

    static LanguageManager *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);
    static QString resolveLanguage(const QString &mode, const QStringList &uiLanguages);

    QString effectiveLanguage() const;
    void applyLanguage();

signals:
    void languageChanged();

private:
    AppSettings *m_settings = nullptr;
    QQmlEngine *m_engine = nullptr;
    QTranslator *m_translator = nullptr;
    QString m_effectiveLanguage = QStringLiteral("en");

    static LanguageManager *s_instance;
};
