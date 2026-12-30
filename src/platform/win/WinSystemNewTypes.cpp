#include "core/SystemNewTypes.h"

#include <QString>

#include <algorithm>
#include <iterator>
#include <string>

#include <shlwapi.h>
#include <windows.h>

namespace {

// 扩展名合法性：不允许空值、空白或路径/文件名非法字符，避免把注册表中的异常键拼进文件名
bool isValidExtension(const QString &extension)
{
    if (extension.isEmpty())
        return false;
    for (const QChar ch : extension) {
        const ushort code = ch.unicode();
        if (code <= 0x1f || ch.isSpace() || ch == QLatin1Char('<') || ch == QLatin1Char('>')
            || ch == QLatin1Char(':') || ch == QLatin1Char('"') || ch == QLatin1Char('/')
            || ch == QLatin1Char('\\') || ch == QLatin1Char('|') || ch == QLatin1Char('?')
            || ch == QLatin1Char('*')) {
            return false;
        }
    }
    return true;
}

// 通过 Shell 关联查询扩展名的本地化友好类型名（如 .txt → “文本文档”）；失败返回空串
QString friendlyDocName(const QString &extension)
{
    const QString associationKey = QLatin1Char('.') + extension;
    const LPCWSTR keyPtr = reinterpret_cast<LPCWSTR>(associationKey.utf16());
    DWORD length = 0;
    AssocQueryStringW(ASSOCF_INIT_DEFAULTTOSTAR, ASSOCSTR_FRIENDLYDOCNAME, keyPtr, nullptr,
                      nullptr, &length);
    if (length == 0)
        return {};
    std::wstring buffer(length, L'\0');
    if (FAILED(AssocQueryStringW(ASSOCF_INIT_DEFAULTTOSTAR, ASSOCSTR_FRIENDLYDOCNAME, keyPtr,
                                 nullptr, buffer.data(), &length))) {
        return {};
    }
    return QString::fromWCharArray(buffer.c_str()).trimmed();
}

} // namespace

QList<SystemNewType> SystemNewTypes::available()
{
    QList<SystemNewType> types;
    HKEY root = nullptr;
    if (RegOpenKeyExW(HKEY_CLASSES_ROOT, L"", 0, KEY_READ, &root) != ERROR_SUCCESS)
        return types;

    // 枚举 HKCR 根下的 .ext 键，仅保留存在 ShellNew 子键的扩展名
    for (DWORD index = 0;; ++index) {
        wchar_t keyName[256];
        DWORD keyNameLength = static_cast<DWORD>(std::size(keyName));
        const LONG status = RegEnumKeyExW(root, index, keyName, &keyNameLength, nullptr, nullptr,
                                           nullptr, nullptr);
        if (status == ERROR_NO_MORE_ITEMS)
            break;
        if (status != ERROR_SUCCESS || keyNameLength < 2 || keyName[0] != L'.')
            continue;

        HKEY extensionKey = nullptr;
        if (RegOpenKeyExW(root, keyName, 0, KEY_READ, &extensionKey) != ERROR_SUCCESS)
            continue;
        HKEY shellNewKey = nullptr;
        const bool hasShellNew =
            RegOpenKeyExW(extensionKey, L"ShellNew", 0, KEY_READ, &shellNewKey) == ERROR_SUCCESS;
        if (shellNewKey)
            RegCloseKey(shellNewKey);
        RegCloseKey(extensionKey);
        if (!hasShellNew)
            continue;

        const QString extension =
            QString::fromWCharArray(keyName + 1, static_cast<int>(keyNameLength) - 1)
                .trimmed()
                .toLower();
        if (!isValidExtension(extension))
            continue;

        SystemNewType type;
        type.extension = extension;
        type.displayName = friendlyDocName(extension);
        if (type.displayName.isEmpty())
            type.displayName = extension;
        types.append(type);
    }
    RegCloseKey(root);

    std::sort(types.begin(), types.end(), [](const SystemNewType &left,
                                             const SystemNewType &right) {
        const int nameCompare =
            QString::compare(left.displayName, right.displayName, Qt::CaseInsensitive);
        if (nameCompare != 0)
            return nameCompare < 0;
        return QString::compare(left.extension, right.extension, Qt::CaseInsensitive) < 0;
    });
    return types;
}
