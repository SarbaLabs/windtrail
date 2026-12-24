// SPDX-License-Identifier: GPL-3.0-or-later
#include "trail.h"

#include <QLineF>
#include <algorithm>
#include <cmath>

namespace WindTrail
{

Path smoothPath(const Path &points, int level)
{
    if (level <= 0 || points.size() < 3) {
        return points;
    }

    // Measure the smoothing window in logical pixels. Applying a fixed number
    // of subdivisions to raw events barely rounds turns on high-rate mice.
    double length = 0;
    for (qsizetype i = 1; i < points.size(); ++i) {
        length += QLineF(points[i - 1], points[i]).length();
    }
    if (length < 1) {
        return {points.first(), points.last()};
    }
    const int count = std::clamp(int(std::ceil(length / 6)), 2, 256);
    const double step = length / count;
    Path uniform(count + 1);
    uniform[0] = points.first();
    uniform[count] = points.last();
    int next = 1;
    double distance = 0;
    for (qsizetype i = 1; i < points.size(); ++i) {
        const QLineF line(points[i - 1], points[i]);
        const double span = line.length();
        while (next < count && span > 0 && next * step <= distance + span) {
            uniform[next] = line.pointAt((next * step - distance) / span);
            ++next;
        }
        distance += span;
    }

    // Reflect at both ends so that even a short stroke stays pinned to the
    // pointer. A sliding sum keeps the cost linear at all four radii.
    constexpr std::array radii{0, 24, 48, 78, 120};
    const int radius = std::clamp(qRound(radii[std::min(level, 4)] / step), 1, count - 1);
    const auto at = [&uniform, count](int index) -> QPointF {
        if (index < 0) {
            return 2 * uniform.first() - uniform[-index];
        }
        if (index > count) {
            return 2 * uniform.last() - uniform[2 * count - index];
        }
        return uniform[index];
    };
    Path result(count + 1);
    result[0] = uniform.first();
    result[count] = uniform.last();
    const int window = 2 * radius + 1;
    QPointF sum = window * uniform.first();
    for (int i = 1; i < count; ++i) {
        sum += at(i + radius) - at(i - radius - 1);
        result[i] = sum / window;
    }
    return result;
}

void Trail::clear()
{
    m_samples.clear();
    m_haveAnchor = false;
    m_recording = false;
    m_speed = 0;
}

void Trail::expire(double cutoff)
{
    // Keep one point before the cutoff to interpolate the moving tail.
    while (active() && m_samples[1].time <= cutoff) {
        m_samples.pop_front();
    }
    if (!active()) {
        m_recording = false;
        m_samples.clear();
    }
}

bool Trail::move(QPointF pos, QPointF previous, double now, const Settings &settings)
{
    if (pos == previous) {
        return false;
    }
    expire(now - settings.duration);
    const double distance = QLineF(m_anchor.pos, pos).length();
    if (!m_haveAnchor || now - m_anchor.time > settings.duration || distance > 420) {
        // Wait for two timed positions. Guessing the first interval can
        // activate the effect on slow devices and after a pointer warp.
        clear();
        m_anchor = {pos, now};
        m_haveAnchor = true;
        return false;
    }
    if (distance < 1.25) {
        return false; // Accumulate subpixel motion against the same anchor.
    }
    const double elapsed = std::max(0.25, now - m_anchor.time);
    const double speed = distance * 1000 / elapsed;
    m_speed = m_speed > 0 ? std::lerp(m_speed, speed, elapsed / (elapsed + 16)) : speed;
    const Sample last = m_anchor;
    m_anchor = {pos, now};

    // Hysteresis lets the cursor slow down in a corner. Below the lower
    // threshold let the stroke expire instead of extending it indefinitely.
    if (m_speed < settings.activationSpeed * 0.55) {
        m_recording = false;
    }
    if (!m_recording) {
        if (m_speed < settings.activationSpeed) {
            return false;
        }
        m_samples.clear();
        m_samples.push_back(last);
        m_recording = true;
    }
    if (active()) {
        // Keep a movable head until enough time or distance has elapsed.
        const Sample &a = m_samples[m_samples.size() - 2];
        const Sample &b = m_samples.back();
        if (b.time - a.time < 3 && QLineF(a.pos, b.pos).length() < 6 && now - b.time < 3) {
            m_samples.pop_back();
        }
    }
    m_samples.push_back(m_anchor);
    if (m_samples.size() > 512) {
        m_samples.pop_front();
    }
    return true;
}

double Trail::padding(double thickness)
{
    // Maximum halo radius, speed scaling, soft edge and antialias margin.
    return std::ceil(9.5 * thickness * 1.1 * 1.25) + 2;
}

Path Trail::path(double now, const Settings &settings)
{
    const double cutoff = now - settings.duration;
    expire(cutoff);
    if (!active()) {
        return {};
    }
    Path points;
    points.reserve(m_samples.size());
    for (const Sample &s : m_samples) {
        points.append(s.pos);
    }
    const Sample &a = m_samples[0];
    const Sample &b = m_samples[1];
    if (cutoff > a.time && b.time > a.time) {
        points[0] = QLineF(a.pos, b.pos).pointAt((cutoff - a.time) / (b.time - a.time));
    }
    return smoothPath(points, settings.smoothness);
}

double Trail::widthFactor() const
{
    // Apply a small speed response to the whole stroke, never to individual
    // segments. Slowing down in a corner must not punch holes in the line.
    return 0.9 + 0.2 * std::min(1.0, m_speed / 2000);
}

double Trail::opacity(double now, const Settings &settings) const
{
    if (!active()) {
        return 0;
    }
    const double remaining = 1 - (now - m_samples.back().time) / settings.duration;
    const double t = std::clamp(remaining / 0.55, 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

} // namespace WindTrail
