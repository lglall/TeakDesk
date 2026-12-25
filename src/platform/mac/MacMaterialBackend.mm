#include "MacMaterialBackend.h"

#include <QWindow>

#import <AppKit/AppKit.h>

namespace {

// 手动管理 NSVisualEffectView 生命周期（MRC 文件），从宿主视图移除后再释放
void releaseEffect(NSVisualEffectView *effect)
{
    if (!effect)
        return;
    [effect removeFromSuperview];
    [effect release];
}

} // namespace

MacMaterialBackend::MacMaterialBackend(QObject *parent)
    : MaterialBackend(parent)
{
}

MacMaterialBackend::~MacMaterialBackend()
{
    for (auto it = m_effectViews.begin(); it != m_effectViews.end(); ++it)
        releaseEffect(static_cast<NSVisualEffectView *>(it.value()));
    m_effectViews.clear();
}

MaterialBackend::Capabilities MacMaterialBackend::capabilities() const
{
    return Capabilities{true, true, false};
}

void MacMaterialBackend::applyToWindow(QWindow *window, const QString &theme, EffectiveMaterial material)
{
    // 在窗口宿主 NSView 底部插入 NSVisualEffectView 实现系统原生毛玻璃；
    // 深色/浅色通过 appearance 切换，关闭材质时移除视图，窗口销毁前由 detachWindow 清理
    if (!window)
        return;
    NSView *hostView = reinterpret_cast<NSView *>(window->winId());
    if (!hostView)
        return;

    const bool wantsBlur = material == EffectiveMaterial::Frosted;
    NSVisualEffectView *effect = static_cast<NSVisualEffectView *>(m_effectViews.value(window, nullptr));

    if (!wantsBlur) {
        if (effect) {
            releaseEffect(effect);
            m_effectViews.remove(window);
        }
        return;
    }

    if (!effect) {
        effect = [[NSVisualEffectView alloc] initWithFrame:[hostView bounds]];
        effect.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        effect.blendingMode = NSVisualEffectBlendingModeBehindWindow;
        effect.material = NSVisualEffectMaterialUnderWindowBackground;
        effect.state = NSVisualEffectStateActive;
        [hostView addSubview:effect positioned:NSWindowBelow relativeTo:nil];
        m_effectViews.insert(window, effect);
    }

    const bool dark = theme == QLatin1String("dark");
    effect.appearance = [NSAppearance appearanceNamed:(dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua)];
}

void MacMaterialBackend::detachWindow(QWindow *window)
{
    if (!window)
        return;
    NSVisualEffectView *effect = static_cast<NSVisualEffectView *>(m_effectViews.take(window));
    releaseEffect(effect);
}
