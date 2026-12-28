#include "core/DesktopLayer.h"

#include <QWindow>

#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>

void DesktopLayer::apply(QWindow *window)
{
    // winId() 返回内容视图 NSView，窗口层级须设置在其所属的 NSWindow 上
    NSView *view = reinterpret_cast<NSView *>(window ? window->winId() : nullptr);
    NSWindow *nsWindow = view ? [view window] : nil;
    if (!nsWindow)
        return;

    // 桌面图标层之上、普通应用窗口（level 0）之下：覆盖壁纸与图标，仍低于一切应用窗口
    nsWindow.level = static_cast<NSWindowLevel>(kCGDesktopIconWindowLevel + 1);
    // Stationary：Mission Control 与"显示桌面"不推移该窗口；CanJoinAllSpaces：随所有空间显示；
    // IgnoresCycle：不参与 Cmd+` 与 Mission Control 的窗口循环
    nsWindow.collectionBehavior = NSWindowCollectionBehaviorStationary
                                | NSWindowCollectionBehaviorCanJoinAllSpaces
                                | NSWindowCollectionBehaviorIgnoresCycle;
    nsWindow.isExcludedFromWindowsMenu = YES;
    nsWindow.hidesOnDeactivate = NO;
}
