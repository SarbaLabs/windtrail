// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"

#include <KConfigGroup>
#include <QGuiApplication>
#include <QPalette>
#include <algorithm>
#include <cmath>

namespace WindTrail
{

Settings Settings::read(const KConfigGroup &group)
{
    Settings s;
    s.color = group.readEntry("Color", s.color);
    if (!s.color.isValid()) {
        s.color = Crimson;
    }
    s.color.setAlpha(255);
    s.useHighlight = group.readEntry("UseHighlight", false);
    const auto factor = [&group](const char *key, double low, double high) {
        const double value = group.readEntry(key, 1.0);
        return std::isfinite(value) ? std::clamp(value, low, high) : 1.0;
    };
    s.thickness = factor("Thickness", 0.35, 3.0);
    s.intensity = factor("Intensity", 0.15, 2.0);
    s.duration = std::clamp(group.readEntry("TrailDuration", s.duration), 120, 650);
    s.activationSpeed = std::clamp(group.readEntry("ActivationSpeed", s.activationSpeed), 100, 1600);
    s.smoothness = std::clamp(group.readEntry("Smoothness", s.smoothness), 0, 4);
    s.disableInFullscreen = group.readEntry("DisableInFullscreen", s.disableInFullscreen);
    return s;
}

void Settings::write(KConfigGroup &group) const
{
    // Keep the last fixed color even when Plasma is supplying the visible color.
    group.writeEntry("Color", color);
    group.writeEntry("UseHighlight", useHighlight);
    group.writeEntry("Thickness", thickness);
    group.writeEntry("Intensity", intensity);
    group.writeEntry("TrailDuration", duration);
    group.writeEntry("ActivationSpeed", activationSpeed);
    group.writeEntry("Smoothness", smoothness);
    group.writeEntry("DisableInFullscreen", disableInFullscreen);
}

QColor Settings::effectiveColor() const
{
    return useHighlight ? QGuiApplication::palette().color(QPalette::Active, QPalette::Highlight) : color;
}

Layers layers(const Settings &settings)
{
    const QColor base = settings.effectiveColor();
    const auto layer = [&](double diameter, double tint, double opacity) {
        const auto channel = [tint](double value) {
            return tint < 0 ? value * (1 + tint) : value + (1 - value) * tint;
        };
        return Layer{diameter * settings.thickness,
                     QColor::fromRgbF(channel(base.redF()), channel(base.greenF()), channel(base.blueF()),
                                      std::min(1.0, opacity * settings.intensity))};
    };
    return {layer(19.0, -0.28, 0.12), layer(9.0, 0.0, 0.42), layer(2.4, 0.72, 0.82)};
}

} // namespace WindTrail
