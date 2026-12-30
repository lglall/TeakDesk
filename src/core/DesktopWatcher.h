#pragma once

#include <QObject>

// 系统桌面双击监听统一入口：主窗口隐藏期间检测系统桌面空白区域左键双击，用于重新显示主窗口。
// 仅在主窗口隐藏时启用，平台层使用事件驱动的系统鼠标钩子/全局监听，不新增 Timer、轮询、
// 动画或线程；检测到后经排队调用发出 desktopDoubleClicked()，由 WindowManager 显示主窗口。
// Windows 使用 WH_MOUSE_LL 并排除桌面图标；macOS 使用 NSEvent 全局监听（无权限时降级）；
// Linux 等无安全全局输入监听能力的平台降级为空操作。
class DesktopWatcher : public QObject
{
    Q_OBJECT

public:
    explicit DesktopWatcher(QObject *parent = nullptr);
    ~DesktopWatcher() override;

    // 启用/禁用监听；重复调用幂等，禁用时拆除系统钩子并清空双击状态
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

signals:
    // 主窗口隐藏期间在系统桌面空白区域检测到左键双击
    void desktopDoubleClicked();

private:
    bool m_enabled = false;
};
