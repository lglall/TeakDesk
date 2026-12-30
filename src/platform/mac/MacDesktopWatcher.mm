#include "core/DesktopWatcher.h"

#include <QMetaObject>

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#import <CoreGraphics/CoreGraphics.h>

namespace {

id g_eventMonitor = nil;
DesktopWatcher *g_watcher = nullptr;

// 判断指针处是否位于可见系统桌面空白区域：桌面图标等桌面元素已被排除，若有普通窗口覆盖该点则不触发
bool isDesktopBlankAt(CGPoint point)
{
    CFArrayRef windows = CGWindowListCopyWindowInfo(
        kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
    if (!windows)
        return false;
    bool covered = false;
    const CFIndex count = CFArrayGetCount(windows);
    for (CFIndex i = 0; i < count; ++i) {
        CFDictionaryRef info = static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(windows, i));
        CGRect bounds = CGRectZero;
        if (!CGRectMakeWithDictionaryRepresentation(
                static_cast<CFDictionaryRef>(CFDictionaryGetValue(info, kCGWindowBounds)), &bounds)) {
            continue;
        }
        if (CGRectContainsPoint(bounds, point)) {
            covered = true;
            break;
        }
    }
    CFRelease(windows);
    if (covered)
        return false;

    // 桌面图标由 Finder 的桌面无障碍元素承载；能取到元素且角色为图标/文本时排除
    AXUIElementRef systemWide = AXUIElementCreateSystemWide();
    if (!systemWide)
        return true;
    AXUIElementRef element = nullptr;
    bool overIcon = false;
    if (AXUIElementCopyElementAtPosition(systemWide, point.x, point.y, &element) == kAXErrorSuccess
        && element) {
        CFTypeRef roleValue = nullptr;
        if (AXUIElementCopyAttributeValue(element, kAXRoleAttribute, &roleValue) == kAXErrorSuccess
            && roleValue) {
            const CFStringRef role = static_cast<CFStringRef>(roleValue);
            overIcon = CFEqual(role, kAXImageRole) || CFEqual(role, kAXStaticTextRole);
            CFRelease(roleValue);
        }
        CFRelease(element);
    }
    CFRelease(systemWide);
    return !overIcon;
}

} // namespace

DesktopWatcher::DesktopWatcher(QObject *parent)
    : QObject(parent)
{
}

DesktopWatcher::~DesktopWatcher()
{
    setEnabled(false);
}

void DesktopWatcher::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;
    m_enabled = enabled;

    if (enabled) {
        g_watcher = this;
        DesktopWatcher *watcher = this;
        g_eventMonitor = [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown
                                                                 handler:^(NSEvent *event) {
            if (event.clickCount < 2)
                return;
            const CGPoint point = CGEventGetLocation(event.CGEvent);
            QMetaObject::invokeMethod(
                watcher,
                [watcher, point]() {
                    if (watcher->isEnabled() && g_watcher == watcher
                        && isDesktopBlankAt(point))
                        emit watcher->desktopDoubleClicked();
                },
                Qt::QueuedConnection);
        }];
        if (!g_eventMonitor) {
            g_watcher = nullptr;
            m_enabled = false;
        }
        return;
    }

    if (g_eventMonitor) {
        [NSEvent removeMonitor:g_eventMonitor];
        g_eventMonitor = nil;
    }
    if (g_watcher == this)
        g_watcher = nullptr;
}
