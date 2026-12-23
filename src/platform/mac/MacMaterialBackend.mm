#include "MacMaterialBackend.h"

#include <QWindow>

#import <AppKit/AppKit.h>

namespace {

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

void MacMaterialBackend::applyToWindow(QWindow *window, const QString &theme)
{
    if (!window)
        return;
    NSView *hostView = reinterpret_cast<NSView *>(window->winId());
    if (!hostView)
        return;

    const EffectiveMaterial current = effectiveMaterial();
    const bool wantsBlur = current == EffectiveMaterial::Frosted || current == EffectiveMaterial::LiquidGlass;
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
