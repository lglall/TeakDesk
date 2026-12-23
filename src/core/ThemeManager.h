#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

class AppSettings;
class QJSEngine;
class QQmlEngine;

class ThemeManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString effectiveTheme READ effectiveTheme NOTIFY effectiveThemeChanged)

public:
    explicit ThemeManager(AppSettings *settings, QObject *parent = nullptr);
    ~ThemeManager() override;

    static ThemeManager *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);
    static QString resolveTheme(const QString &mode, Qt::ColorScheme systemScheme);

    QString effectiveTheme() const;

signals:
    void effectiveThemeChanged();

private:
    void refresh();

    AppSettings *m_settings = nullptr;
    QString m_effectiveTheme;

    static ThemeManager *s_instance;
};
