// SPDX-License-Identifier: GPL-3.0-or-later
#include "trail.h"

#include <QLineF>
#include <cmath>

using namespace WindTrail;

int main()
{
    const Path corner{{0, 0}, {200, 0}, {200, 200}};
    if (smoothPath(corner, 0) != corner) {
        qFatal("Level zero should preserve the input");
    }
    Path dense;
    for (int i = 0; i <= 400; ++i) {
        dense.append({double(std::min(200, i)), double(std::max(0, i - 200))});
    }
    double previous = 0;
    for (int level = 1; level <= 4; ++level) {
        const auto path = smoothPath(corner, level);
        const auto sampled = smoothPath(dense, level);
        if (path.first() != corner.first() || path.last() != corner.last() || path.size() != sampled.size()) {
            qFatal("Lost an endpoint or changed the resampling interval");
        }
        double closest = 200;
        for (qsizetype i = 0; i < path.size(); ++i) {
            closest = std::min(closest, QLineF(corner[1], path[i]).length());
            if (QLineF(path[i], sampled[i]).length() > 0.01) {
                qFatal("Smoothing depends on event density");
            }
        }
        qInfo("Level %d rounds a 90 degree bend by %.1f px", level, closest);
        if (closest <= previous + 4) {
            qFatal("Insufficient smoothing progression");
        }
        previous = closest;
    }

    const Settings settings;
    Trail trail;
    for (int i = 1; i <= 4000; ++i) {
        trail.move({i * 0.125, 0}, {(i - 1) * 0.125, 0}, i * 0.125, settings);
    }
    const auto path = trail.path(500, settings);
    if (path.size() < 2 || path.size() > 257 || std::abs(path.first().x() - 170) > 0.1 || path.last().x() < 498) {
        qFatal("8 kHz motion lost samples or has the wrong duration");
    }
    if (trail.opacity(500, settings) != 1 || trail.opacity(800, settings) >= 0.2 || !trail.path(831, settings).isEmpty()) {
        qFatal("The trail did not fade out and expire");
    }
    for (int i = 1; i <= 100; ++i) {
        trail.move({500.0 + i, 0}, {499.0 + i, 0}, 900 + i * 10, settings);
    }
    trail.move({620, 0}, {600, 0}, 1901, settings);
    if (!trail.active()) {
        qFatal("A fast move should trigger a trail");
    }
    for (int i = 1; i <= 100; ++i) {
        trail.move({620.0 + i, 0}, {619.0 + i, 0}, 1901 + i * 10, settings);
    }
    if (trail.active()) {
        qFatal("Slow movement kept a fast stroke alive");
    }
    trail.clear();
    trail.move({10, 10}, {0, 0}, 1000, settings);
    trail.move({1000, 10}, {10, 10}, 1001, settings);
    if (trail.active()) {
        qFatal("Unexpected trail across a pointer warp");
    }
    for (int i = 1; i <= 100; ++i) {
        trail.move({1000.0 + i, 10}, {999.0 + i, 10}, 1001 + 10 * i, settings);
    }
    if (trail.active()) {
        qFatal("Slow movements should not start a trail");
    }
}
