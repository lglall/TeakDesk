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
    if (m_engine)
        m_engine->retranslate();
    emit languageChanged();
}
