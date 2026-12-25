// 覆盖语言解析规则：固定语言与 system 按系统 UI 语言列表回退
#include <QtTest>

#include "LanguageManager.h"

class TestLanguage : public QObject
{
    Q_OBJECT

private slots:
    void fixedModes();
    void systemFollowsUiLanguages();
};

void TestLanguage::fixedModes()
{
    const QStringList zhSystem{QStringLiteral("zh-CN"), QStringLiteral("en-US")};
    const QStringList enSystem{QStringLiteral("en-US")};

    QCOMPARE(LanguageManager::resolveLanguage(QStringLiteral("zh_CN"), enSystem), QStringLiteral("zh_CN"));
    QCOMPARE(LanguageManager::resolveLanguage(QStringLiteral("en"), zhSystem), QStringLiteral("en"));
}

void TestLanguage::systemFollowsUiLanguages()
{
    const QString mode = QStringLiteral("system");

    QCOMPARE(LanguageManager::resolveLanguage(mode, {QStringLiteral("zh-CN"), QStringLiteral("en-US")}),
             QStringLiteral("zh_CN"));
    QCOMPARE(LanguageManager::resolveLanguage(mode, {QStringLiteral("zh-Hans-CN")}), QStringLiteral("zh_CN"));
    QCOMPARE(LanguageManager::resolveLanguage(mode, {QStringLiteral("zh-TW")}), QStringLiteral("zh_CN"));
    QCOMPARE(LanguageManager::resolveLanguage(mode, {QStringLiteral("en-US")}), QStringLiteral("en"));
    QCOMPARE(LanguageManager::resolveLanguage(mode, {QStringLiteral("fr-FR"), QStringLiteral("zh-CN")}),
             QStringLiteral("zh_CN"));
    QCOMPARE(LanguageManager::resolveLanguage(mode, {}), QStringLiteral("en"));
}

QTEST_GUILESS_MAIN(TestLanguage)
#include "tst_language.moc"
