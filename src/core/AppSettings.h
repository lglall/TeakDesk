#pragma once

#include <QObject>
#include <QSettings>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

class AppSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString themeMode READ themeMode WRITE setThemeMode NOTIFY themeModeChanged)
    Q_PROPERTY(QString material READ material WRITE setMaterial NOTIFY materialChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)

public:
    // 不可默认构造：确保 QML 单例必须通过 create() 返回 C++ 持有的同一实例
    explicit AppSettings(const QString &filePath, QObject *parent = nullptr);
    ~AppSettings() override;

    static AppSettings *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);
    static QString defaultFilePath();

    QString themeMode() const;
    void setThemeMode(const QString &themeMode);

    QString material() const;
    void setMaterial(const QString &material);

    QString language() const;
    void setLanguage(const QString &language);

signals:
    void themeModeChanged();
    void materialChanged();
    void languageChanged();

private:
    QSettings m_settings;
    QString m_themeMode;
    QString m_material;
    QString m_language;

    static AppSettings *s_instance;
};
