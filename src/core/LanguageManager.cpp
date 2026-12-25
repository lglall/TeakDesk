#include "LanguageManager.h"

#include "AppSettings.h"
#include "core/Logging.h"

#include <QCoreApplication>
#include <QLocale>
#include <QQmlEngine>
#include <QTranslator>

LanguageManager *LanguageManager::s_instance = nullptr;

LanguageManager *LanguageManager::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

QString LanguageManager::resolveLanguage(const QString &mode, const QStringList &uiLanguages)
{
    // 显式设置优先；system 模式下只要系统首选语言列表包含中文即切简体中文，否则英文
    if (mode == QLatin1String("zh_CN"))
        return QStringLiteral("zh_CN");
    if (mode == QLatin1String("en"))
        return QStringLiteral("en");

    for (const QString &language : uiLanguages) {
        if (language.startsWith(QLatin1String("zh"), Qt::CaseInsensitive))
            return QStringLiteral("zh_CN");
    }
    return QStringLiteral("en");
}

LanguageManager::LanguageManager(AppSettings *settings, QQmlEngine *engine, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_engine(engine)
{
    s_instance = this;
    connect(m_settings, &AppSettings::languageChanged, this, &LanguageManager::applyLanguage);
    applyLanguage();
}

LanguageManager::~LanguageManager()
{
    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator);
        delete m_translator;
        m_translator = nullptr;
    }
    if (s_instance == this)
        s_instance = nullptr;
}

QString LanguageManager::effectiveLanguage() const
{
    return m_effectiveLanguage;
}

void LanguageManager::applyLanguage()
{
    const QString next = resolveLanguage(m_settings->language(), QLocale::system().uiLanguages());

    // 先卸载旧翻译器，再按需安装中文翻译器；英文为源语言无需加载 .qm
    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator);
        delete m_translator;
        m_translator = nullptr;
    }

    if (next == QLatin1String("zh_CN")) {
        auto *translator = new QTranslator(this);
        if (translator->load(QLocale(QStringLiteral("zh_CN")), QStringLiteral("teakdesk"),
                             QStringLiteral("_"), QStringLiteral(":/i18n"))) {
            QCoreApplication::installTranslator(translator);
            m_translator = translator;
        } else {
            qCWarning(lcCore) << "Failed to load zh_CN translation from :/i18n";
            delete translator;
        }
    }

    m_effectiveLanguage = next;
    // 让 QML 引擎重新求值所有 qsTr 绑定，再通知 C++ 侧刷新菜单/模型文案
    if (m_engine)
        m_engine->retranslate();
    emit languageChanged();
}
