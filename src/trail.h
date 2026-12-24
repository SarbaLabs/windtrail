// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings.h"

#include <QList>
#include <QPointF>
#include <QRectF>
#include <deque>

namespace WindTrail
{

using Path = QList<QPointF>;
Path smoothPath(const Path &points, int level);

class Trail
{
public:
    bool move(QPointF pos, QPointF previous, double now, const Settings &settings);
    void clear();
    bool active() const { return m_samples.size() >= 2; }
    static double padding(double thickness);
    Path path(double now, const Settings &settings);
    double widthFactor() const;
    double opacity(double now, const Settings &settings) const;

private:
    struct Sample {
        QPointF pos;
        double time;
    };
    void expire(double cutoff);

    std::deque<Sample> m_samples;
    Sample m_anchor{};
    bool m_haveAnchor = false;
    bool m_recording = false;
    double m_speed = 0;
};

} // namespace WindTrail
