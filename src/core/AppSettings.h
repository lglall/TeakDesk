#pragma once

#include <QObject>
#include <QSettings>
#include <QUrl>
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
    Q_PROPERTY(QString effect READ effect WRITE setEffect NOTIFY effectChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString backgroundImage READ backgroundImage WRITE setBackgroundImage NOTIFY backgroundImageChanged)
    Q_PROPERTY(QUrl backgroundImageUrl READ backgroundImageUrl NOTIFY backgroundImageChanged)
    Q_PROPERTY(bool autoStart READ autoStart WRITE setAutoStart NOTIFY autoStartChanged)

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

    QString effect() const;
    void setEffect(const QString &effect);

    QString language() const;
    void setLanguage(const QString &language);

    QString backgroundImage() const;
    void setBackgroundImage(const QString &backgroundImage);
    QUrl backgroundImageUrl() const;

    bool autoStart() const;
    void setAutoStart(bool autoStart);

signals:
    void themeModeChanged();
    void materialChanged();
    void effectChanged();
    void languageChanged();
    void backgroundImageChanged();
    void autoStartChanged();

private:
    QSettings m_settings;
    QString m_themeMode;
    QString m_material;
    QString m_effect;
    QString m_language;
    QString m_backgroundImage;
    bool m_autoStart = false;

    static AppSettings *s_instance;
};
