#pragma once

#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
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
    // 数据目录：默认 AppDataLocation，同时作为 deskSDK.sys.dataDir 与拖出文件 desktop 子目录的根目录
    Q_PROPERTY(QString dataDirectory READ dataDirectory WRITE setDataDirectory NOTIFY dataDirectoryChanged)
    Q_PROPERTY(QString defaultDataDirectory READ defaultDataDirectoryValue CONSTANT)
    Q_PROPERTY(QString clockStyle READ clockStyle WRITE setClockStyle NOTIFY clockStyleChanged)
    Q_PROPERTY(QStringList clockTimeZones READ clockTimeZones NOTIFY clockTimeZonesChanged)
    Q_PROPERTY(QVariantMap clockTimeZoneNames READ clockTimeZoneNames NOTIFY clockTimeZoneNamesChanged)

public:
    // 不可默认构造：确保 QML 单例必须通过 create() 返回 C++ 持有的同一实例
    explicit AppSettings(const QString &filePath, QObject *parent = nullptr);
    ~AppSettings() override;

    static AppSettings *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);
    static QString defaultFilePath();
    // 默认数据目录（QStandardPaths::AppDataLocation 规范路径）；仅用于新文件存储与 SDK dataDir，不迁移既有数据
    static QString defaultDataDirectory();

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

    QString dataDirectory() const;
    void setDataDirectory(const QString &dataDirectory);
    // 供 QML 绑定默认数据目录（与静态 defaultDataDirectory() 同值）
    QString defaultDataDirectoryValue() const;

    QString clockStyle() const;
    void setClockStyle(const QString &clockStyle);

    QStringList clockTimeZones() const;

    /**
     * @brief 勾选或取消时钟显示的时区（QML 可调用）。
     * @param timeZoneId UTC/固定偏移规范时区 ID（如 `UTC`、`UTC+08:00`、`UTC+08:45`）；空串、城市/`Etc/*`、非规范写法或目录外 ID 返回 false。
     * @param selected true 追加（已存在返回 false）；false 移除（不存在或为最后一个时区时返回 false）。
     * @return 是否实际变更了列表；变更会立即写盘并发出 `clockTimeZonesChanged()`。
     */
    Q_INVOKABLE bool setClockTimeZoneSelected(const QString &timeZoneId, bool selected);

    /**
     * @brief 获取已选时区的全局自定义名称映射（QML 只读）。
     * @return 键为已选 UTC/UTC 偏移规范 ID、值为 trim 后非空名称的映射；未设置名称的时区不包含在内。
     */
    QVariantMap clockTimeZoneNames() const;

    /**
     * @brief 设置或清除某个已选时区的全局自定义名称（QML 可调用）。
     * @param timeZoneId 已选中的 UTC/UTC 偏移规范 ID；空串、目录外/非规范 ID 或未选中时区返回 false。
     * @param name 自定义名称；空串或仅空白表示清除该时区的自定义名称（删除映射项）。
     * @return 是否实际变更了映射；变更会立即写盘并发出 `clockTimeZoneNamesChanged()`，
     *         相同值或空名称且原本未设置时返回 false。
     */
    Q_INVOKABLE bool setClockTimeZoneName(const QString &timeZoneId, const QString &name);

signals:
    void themeModeChanged();
    void materialChanged();
    void effectChanged();
    void languageChanged();
    void backgroundImageChanged();
    void autoStartChanged();
    void dataDirectoryChanged();
    void clockStyleChanged();
    void clockTimeZonesChanged();
    void clockTimeZoneNamesChanged();

private:
    QSettings m_settings;
    QString m_themeMode;
    QString m_material;
    QString m_effect;
    QString m_language;
    QString m_backgroundImage;
    bool m_autoStart = false;
    QString m_dataDirectory;
    QString m_clockStyle;
    QStringList m_clockTimeZones;
    QVariantMap m_clockTimeZoneNames;

    // 映射为空时移除设置键，否则写回紧凑 JSON 并同步落盘
    void persistClockTimeZoneNames();

    static AppSettings *s_instance;
};
