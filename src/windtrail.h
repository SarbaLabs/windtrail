/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#pragma once

#include "effect/effect.h"

#include "trail.h"
#include <QElapsedTimer>
#include <memory>

namespace KWin
{

class RibbonRenderer;

class WindTrailEffect final : public Effect
{
    Q_OBJECT

#ifdef WINDTRAIL_PAINT_RETURNS_BOOL
    using PaintResult = bool;
#else
    using PaintResult = void;
#endif

public:
    WindTrailEffect();
    ~WindTrailEffect() override;

    void reconfigure(ReconfigureFlags flags) override;
    void prePaintScreen(ScreenPrePaintData &data) override;
    PaintResult paintScreen(const RenderTarget &renderTarget,
                            const RenderViewport &viewport,
                            int mask,
                            const Region &deviceRegion,
                            LogicalOutput *screen) override;
    void postPaintScreen() override;

    bool isActive() const override;

private:
    void onMouseChanged(const QPointF &pos, const QPointF &previous);
    bool isSuppressed() const;
    void clearTrail();
    double now() const;

    WindTrail::Settings m_settings;
    WindTrail::Trail m_trail;
    WindTrail::Path m_path;
    Region m_damage;
    double m_opacity = 0;
    std::unique_ptr<RibbonRenderer> m_renderer;
    QElapsedTimer m_clock;
};

} // namespace KWin
