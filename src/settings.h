// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QColor>
#include <array>

class KConfigGroup;

namespace WindTrail
{

inline const QString Group = QStringLiteral("Effect-proxyx_windtrail");
inline const QColor Crimson(255, 6, 12);
inline const QColor White(238, 242, 247);
inline const QColor Ice(67, 184, 255);

struct Settings {
    QColor color = Crimson;
    bool useHighlight = false;
    double thickness = 1.0;
    double intensity = 1.0;
    int duration = 330;
    int activationSpeed = 320;
    int smoothness = 2;
    bool disableInFullscreen = true;

    bool operator==(const Settings &) const = default;
    static Settings read(const KConfigGroup &group);
    void write(KConfigGroup &group) const;
    QColor effectiveColor() const;
};

// Diameters in logical pixels at normal speed and 1× thickness.
struct Layer {
    double diameter;
    QColor color;
};
using Layers = std::array<Layer, 3>;
Layers layers(const Settings &settings);

} // namespace WindTrail
