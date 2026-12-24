// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "settings.h"

#include <QList>
#include <QPointF>

namespace WindTrail
{

using Path = QList<QPointF>;
Path smoothPath(const Path &points, int level);

struct Sample {
    QPointF pos;
    double time;
};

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
    QPointF stabilize(const Sample &last, double elapsed, double distance, int level);
    void expire(double cutoff);
    void commitNewPoints(int level);
    void dropFirst();

    QList<Sample> m_samples;
    qsizetype m_painted = 0; // Immutable prefix, shortened only by expiration or the size limit.
    Sample m_anchor{};
    // Raw input statistics are independent of the painted path.
    Sample m_fitMean{};
    QPointF m_trend;
    double m_fitWeight = 0;
    double m_bend = 0;
    bool m_haveAnchor = false;
    bool m_recording = false;
    double m_speed = 0;
};

} // namespace WindTrail
