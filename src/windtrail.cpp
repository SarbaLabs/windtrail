/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "windtrail.h"

#include "renderer.h"
#include "core/renderviewport.h"
#include "effect/effecthandler.h"
#include "effect/effectwindow.h"

#include <KConfigGroup>

namespace KWin
{

WindTrailEffect::WindTrailEffect()
{
    m_clock.start();
    connect(effects, &EffectsHandler::mouseChanged, this, &WindTrailEffect::onMouseChanged);
    connect(effects, &EffectsHandler::screenLockingChanged, this, &WindTrailEffect::clearTrail);
    reconfigure(ReconfigureAll);
}

WindTrailEffect::~WindTrailEffect()
{
    clearTrail();
    if (m_renderer) {
        effects->makeOpenGLContextCurrent();
        m_renderer.reset();
    }
}

double WindTrailEffect::now() const
{
    return m_clock.nsecsElapsed() / 1.0e6;
}

void WindTrailEffect::reconfigure(ReconfigureFlags)
{
    clearTrail();
    m_settings = WindTrail::Settings::read(KConfigGroup(effects->config(), WindTrail::Group));
}

void WindTrailEffect::prePaintScreen(ScreenPrePaintData &data)
{
    if (isSuppressed()) {
        clearTrail();
    } else if (m_trail.active()) {
        const double time = now();
        m_path = m_trail.path(time, m_settings);
        m_opacity = m_trail.opacity(time, m_settings);
        m_damage = RibbonRenderer::damageFor(m_path, m_settings.thickness);
        data.paint |= m_damage;
    }
    effects->prePaintScreen(data);
}

WindTrailEffect::PaintResult WindTrailEffect::paintScreen(const RenderTarget &renderTarget,
                                                         const RenderViewport &viewport,
                                                         int mask,
                                                         const Region &deviceRegion,
                                                         LogicalOutput *screen)
{
#ifdef WINDTRAIL_PAINT_RETURNS_BOOL
    // KWin may have lost its GL context. Stop before issuing any GL calls.
    if (!effects->paintScreen(renderTarget, viewport, mask, deviceRegion, screen)) {
        return false;
    }
#else
    effects->paintScreen(renderTarget, viewport, mask, deviceRegion, screen);
#endif
    if (!m_path.isEmpty() && !isSuppressed() && effects->isOpenGLCompositing()) {
        if (!m_renderer) {
            m_renderer = std::make_unique<RibbonRenderer>();
        }
        if (m_renderer->valid()) {
            const Region damage = deviceRegion & viewport.mapToDeviceCoordinatesAligned(m_damage);
            m_renderer->draw(renderTarget, viewport, damage, m_path, WindTrail::layers(m_settings),
                             m_trail.widthFactor(), m_opacity);
        } else {
            clearTrail();
        }
    }
#ifdef WINDTRAIL_PAINT_RETURNS_BOOL
    return true;
#endif
}

void WindTrailEffect::postPaintScreen()
{
    effects->postPaintScreen();
    if (!m_damage.isEmpty()) {
        // Damage the current stroke for the next frame, including the last
        // frame that erases it. New input extends this region independently.
        effects->addRepaint(m_damage);
    }
}

bool WindTrailEffect::isActive() const
{
    return m_trail.active();
}

void WindTrailEffect::onMouseChanged(const QPointF &pos, const QPointF &previous)
{
    if (isSuppressed() || !effects->isOpenGLCompositing() || (m_renderer && !m_renderer->valid())) {
        clearTrail();
        return;
    }

    if (m_trail.move(pos, previous, now(), m_settings)) {
        // Wake the affected output without walking the history per input event.
        // prePaintScreen expands the damage to cover the smoothed path.
        const double pad = WindTrail::Trail::padding(m_settings.thickness);
        effects->addRepaint(RectF(QRectF(pos, previous).normalized().adjusted(-pad, -pad, pad, pad)));
    }
}

bool WindTrailEffect::isSuppressed() const
{
    if (effects->isScreenLocked()) {
        return true;
    }

    if (m_settings.disableInFullscreen) {
        EffectWindow *window = effects->activeWindow();
        if (window && window->isFullScreen()) {
            return true;
        }
    }

    return false;
}

void WindTrailEffect::clearTrail()
{
    if (!m_damage.isEmpty()) {
        effects->addRepaint(m_damage);
        m_damage = {};
    }
    m_path.clear();
    m_trail.clear();
}

} // namespace KWin

#include "moc_windtrail.cpp"
