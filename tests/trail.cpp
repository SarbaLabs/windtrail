// SPDX-License-Identifier: GPL-3.0-or-later
#include "trail.h"

#include <QLineF>
#include <algorithm>
#include <cmath>

using namespace WindTrail;

namespace
{

void checkSlowCircle(int level, int eventsPerFrame)
{
    Settings settings;
    settings.activationSpeed = 200;
    settings.smoothness = level;
    Trail trail;
    const QPointF center(160, 110);
    constexpr double radius = 50;
    const auto point = [&](int event) {
        return center + QLineF::fromPolar(radius, 6.0 * event / eventsPerFrame).p2();
    };
    Path previous;
    double worstError = 0;
    for (int frame = 0; frame < 90; ++frame) {
        const int last = (frame + 1) * eventsPerFrame;
        for (int i = frame * eventsPerFrame + 1; i <= last; ++i) {
            trail.move(point(i), point(i - 1), i * 1000.0 / (60 * eventsPerFrame), settings);
        }
        const double now = (frame + 1) * 1000.0 / 60;
        const Path current = trail.path(now, settings);
        if (frame < 2) {
            continue;
        }
        if (current.isEmpty() || QLineF(current.last(), point(last)).length() > 1.25) {
            qFatal("The head no longer follows the cursor");
        }
        // Only the clipped tail can change. All surviving vertices, including
        // the previous cursor position, must be identical in the next frame.
        if (!previous.isEmpty()) {
            const auto head = current.lastIndexOf(previous.last());
            if (head < 1) {
                qFatal("Moving the pointer displaced the previously painted head");
            }
            for (qsizetype j = 0; j < head; ++j) {
                if (j >= previous.size() || previous[previous.size() - 1 - j] != current[head - j]) {
                    qFatal("A painted part of the trail moved or rotated");
                }
            }
        }
        for (const auto &p : current) {
            worstError = std::max(worstError, std::abs(QLineF(center, p).length() - radius));
        }
        previous = current;
    }
    if (worstError > 1.0) {
        qFatal("The circle collapsed into a chord (%.2f px error)", worstError);
    }
    const Path fading = trail.path(1587, settings);
    if (fading.size() < 2 || fading.size() >= previous.size()
        || !std::equal(fading.cbegin() + 1, fading.cend(), previous.cend() - (fading.size() - 1))) {
        qFatal("A stationary stroke changed shape while fading");
    }
    qInfo("Level %d, %d Hz input: worst circle vertex error %.3f px", level, eventsPerFrame * 60, worstError);
}

void checkRestartAndHistory()
{
    Settings settings;
    settings.smoothness = 4;
    Trail trail;
    trail.move({0, 0}, {-1, 0}, 0, settings);
    trail.move({16, 0}, {0, 0}, 16, settings);
    const auto before = trail.path(16, settings);
    trail.move({18, 0}, {16, 0}, 116, settings);
    trail.move({34, 0}, {18, 0}, 132, settings);
    const auto resumed = trail.path(132, settings);
    if (before.isEmpty() || resumed.size() <= before.size() || resumed.first(before.size()) != before) {
        qFatal("A brief slowdown discarded a still-visible stroke");
    }

    settings.duration = 650;
    trail.clear();
    // Two 6.5 px input steps per frame at 240 Hz, 3,120 px/s.
    Path line;
    for (int i = 0; i <= 480; ++i) {
        const double now = 1000.0 * i / 480;
        trail.move({6.5 * i, 0}, {6.5 * (i - 1), 0}, now, settings);
        if (i % 2 == 0) {
            line = trail.path(now, settings);
        }
    }
    if (line.isEmpty() || std::abs(line.first().x() - 3120 * 0.35) > 0.01 || line.last().x() != 3120) {
        qFatal("The maximum duration was truncated on a 240 Hz screen");
    }
}

void checkPaintBoundary()
{
    Trail trail;
    Settings settings;
    settings.smoothness = 4;
    trail.move({0, 0}, {-1, 0}, 0, settings);
    trail.move({100, 0}, {0, 0}, 20, settings);
    trail.move({102, 0}, {100, 0}, 21, settings);
    const auto straight = trail.path(21, settings);
    trail.move({102, 2}, {102, 0}, 22, settings);
    trail.move({102, 90}, {102, 2}, 38, settings);
    const auto turn = trail.path(38, settings);
    if (turn.size() <= straight.size() + 1 || turn.first(straight.size()) != straight
        || turn.last() != QPointF(102, 90)) {
        qFatal("A turn across a frame boundary replaced a painted segment");
    }
    const QPointF firstStep = turn[straight.size()] - straight.last();
    if (firstStep.x() <= 0 || firstStep.y() >= firstStep.x()) {
        qFatal("The new curve did not continue along the incoming tangent");
    }
    for (const QPointF &point : turn) {
        if (point.x() > 110) {
            qFatal("A sharp turn overshot its fixed corner by more than 8 px");
        }
    }
    if (trail.path(39, settings) != turn) {
        qFatal("Repainting the same input moved the curve");
    }
    trail.clear();
    trail.move({80, 60}, {0, 0}, 50, settings);
    trail.move({80, 150}, {80, 60}, 65, settings);
    const auto restarted = trail.path(66, settings);
    for (const auto &p : restarted) {
        if (p.x() != 80) {
            qFatal("A previous gesture still affects a fresh stroke");
        }
    }
}

} // namespace

int main()
{
    checkPaintBoundary();
    checkRestartAndHistory();
    for (int level = 0; level <= 4; ++level) {
        checkSlowCircle(level, 1);
        checkSlowCircle(level, 8);
    }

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
