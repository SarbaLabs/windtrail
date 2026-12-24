// SPDX-License-Identifier: GPL-3.0-or-later
#include "trail.h"

#include <QLineF>
#include <algorithm>
#include <cmath>

namespace WindTrail
{

namespace
{

// Includes interpolated vertices. Leave room for 650 ms at 240 Hz while
// bounding work on abnormally large or exceptionally frequent inputs.
constexpr qsizetype MaxSamples = 1024;

// Bend only the new segment towards the incoming tangent. The correction
// vanishes at the pointer, or earlier for long movements. Suppress it on
// reversals to avoid drawing a loop past the turn.
void joinCurve(QList<Sample> &points, QPointF tangent, double step, double reach)
{
    const QPointF outgoing = points[1].pos - points.first().pos;
    const double firstStep = std::hypot(outgoing.x(), outgoing.y());
    if (firstStep < 0.001) {
        return;
    }
    const QPointF direction = outgoing / firstStep;
    const double alignment = std::clamp(QPointF::dotProduct(tangent, direction), -1.0, 1.0);
    const double strength = std::min(1.0, 1 + alignment);
    const QPointF correction = (tangent - direction) * (strength * firstStep / step);
    const double length = (points.size() - 1) * step;
    // A sudden right angle cannot be rounded retroactively. Shorten the
    // forward bend there so it cannot form a long hook beyond the corner.
    const double bend = 1 - std::max(0.0, alignment);
    const double span = std::min(length, reach / (1 + 2 * bend * bend));
    for (qsizetype i = 1; i + 1 < points.size() && i * step < span; ++i) {
        const double s = i * step;
        const double falloff = 1 - s / span;
        // A cubic Hermite offset must return to zero slope if it finishes
        // inside this batch. At the tip it can retain a little curvature.
        const double slope = span < length ? falloff : (1 + falloff) * 0.5;
        points[i].pos += correction * (s * falloff * slope);
    }
}

// The first point is the fixed joint to the previous frame. All other
// points are new and can still be smoothed before their first paint.
QList<Sample> smoothNewPoints(QList<Sample> input, int level, QPointF incoming)
{
    if (level <= 0 || input.size() < 2) {
        return input;
    }
    const double incomingLength = std::hypot(incoming.x(), incoming.y());
    const bool hasTangent = incomingLength > 0.001;
    if (hasTangent) {
        incoming /= incomingLength;
    }
    if (input.size() == 2 && !hasTangent) {
        return input;
    }
    if (hasTangent && input.size() <= 4) {
        // Straight motion needs no intermediate vertices.
        const QPointF start = input.first().pos;
        const auto aligned = [=](const Sample &sample) {
            const QPointF d = sample.pos - start;
            return std::abs(incoming.x() * d.y() - incoming.y() * d.x()) < 0.01;
        };
        if (std::all_of(input.cbegin() + 1, input.cend(), aligned)) {
            return input;
        }
    }
    double length = 0;
    for (qsizetype i = 1; i < input.size(); ++i) {
        length += QLineF(input[i - 1].pos, input[i].pos).length();
    }
    if (length < 1) {
        return {input.first(), input.last()};
    }

    // Uniform arc-length samples keep polling density out of the filter.
    // Interpolate their times too, so expiration follows the painted curve.
    const int count = std::clamp(int(std::ceil(length / 6)), length < 12 ? 3 : 5, 256);
    const double step = length / count;
    QList<Sample> result(count + 1);
    result[0] = input.first();
    result[count] = input.last();
    int next = 1;
    double distance = 0;
    for (qsizetype i = 1; i < input.size(); ++i) {
        const auto &a = input[i - 1];
        const auto &b = input[i];
        const QLineF line(a.pos, b.pos);
        const double span = line.length();
        while (next < count && span > 0 && next * step <= distance + span) {
            const double t = (next * step - distance) / span;
            result[next++] = {line.pointAt(t), std::lerp(a.time, b.time, t)};
        }
        distance += span;
    }

    constexpr std::array radii{0, 24, 48, 78, 120};
    const double reach = radii[std::min(level, 4)];
    // Never average across a whole short gesture, even if several events
    // arrived together. Shrink the window near either fixed endpoint.
    if (input.size() > 2 && count >= 4) {
        const int radius = std::min(qRound(reach / step), count / 4);
        Path sums(count + 2);
        for (int i = 0; i <= count; ++i) {
            sums[i + 1] = sums[i] + result[i].pos;
        }
        for (int i = 1; i < count; ++i) {
            const int r = std::min({radius, i, count - i});
            result[i].pos = (sums[i + r + 1] - sums[i - r]) / (2 * r + 1);
        }
    }

    if (hasTangent) {
        joinCurve(result, incoming, step, reach);
    }
    return result;
}

} // namespace

Path smoothPath(const Path &points, int level)
{
    QList<Sample> input;
    input.reserve(points.size());
    for (const QPointF &point : points) {
        input.append({point, 0});
    }
    Path path;
    const auto samples = smoothNewPoints(input, level, {});
    path.reserve(samples.size());
    for (const auto &s : samples) {
        path.append(s.pos);
    }
    return path;
}

void Trail::clear()
{
    m_samples.clear();
    m_painted = 0;
    m_haveAnchor = false;
    m_recording = false;
    m_speed = 0;
}

void Trail::dropFirst()
{
    m_samples.pop_front();
    if (m_painted > 0) {
        --m_painted;
    }
}

void Trail::expire(double cutoff)
{
    // Keep one point before the cutoff to interpolate the moving tail.
    while (active() && m_samples[1].time <= cutoff) {
        dropFirst();
    }
    if (!active()) {
        m_recording = false;
        m_samples.clear();
        m_painted = 0;
    }
}

QPointF Trail::stabilize(const Sample &last, double elapsed, double distance, int level)
{
    const QPointF pos = m_anchor.pos;
    if (level <= 0) {
        return pos;
    }
    if (m_fitWeight == 0) {
        m_fitMean = last;
        m_trend = {};
        m_fitWeight = elapsed;
    }

    // Fit a line through recent raw positions. The time/position covariance
    // gives its direction. Weight by elapsed time, independently of paints.
    const double alpha = elapsed / (m_fitWeight + elapsed);
    m_fitWeight = std::min(190.0, m_fitWeight + elapsed);
    const QPointF delta = pos - m_fitMean.pos;
    m_fitMean.time = std::lerp(m_fitMean.time, m_anchor.time, alpha);
    m_fitMean.pos += delta * alpha;
    m_trend += (delta * (m_anchor.time - m_fitMean.time) - m_trend) * alpha;

    // Keep forward progress exact. Only suppress small excursions across
    // the fitted line, and let deliberate changes of course start a new fit.
    const double length = std::hypot(m_trend.x(), m_trend.y());
    if (length < 0.001) {
        return pos;
    }
    const QPointF axis = m_trend / length;
    const QPointF normal(-axis.y(), axis.x());
    const double span = QPointF::dotProduct(pos - m_fitMean.pos, axis);
    const double offset = QPointF::dotProduct(pos - m_fitMean.pos, normal);

    // Alternating offsets cancel. A sustained offset signals a real bend.
    // React sooner if one step covers much of the estimated straight run.
    constexpr double release = 8; // Logical pixels from the fitted line.
    const double fraction = std::min(1.0, distance / std::max(20.0, span));
    const double rate = std::max(elapsed / 65, fraction);
    m_bend = std::lerp(m_bend, std::clamp(offset, -release, release), rate / (rate + 1));
    if (span < 0 || std::abs(offset) >= release) {
        m_fitWeight = 0;
        return pos;
    }

    // Ease in as the heading becomes reliable. Taper the correction from
    // 4 to 8 px of deviation, bounding the shift itself to 4 px at level 4.
    const double confidence = std::clamp((span - 20) / 14, 0.0, 1.0);
    const double straight = std::clamp(2.2 - std::abs(m_bend), 0.0, 1.0);
    const double falloff = std::min(1.0, (release - std::abs(offset)) / (release * 0.5));
    return pos - normal * (offset * level * 0.25 * confidence * straight * falloff);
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
        // A brief slowdown can end before the old stroke has faded. Keep
        // its fixed vertices and continue from the new movement's origin.
        m_samples.push_back(last);
        m_fitWeight = 0;
        m_bend = 0;
        m_recording = true;
    }
    if (active() && m_samples.size() > m_painted) {
        // Coalescing must never replace an already displayed point.
        const Sample &a = m_samples[m_samples.size() - 2];
        const Sample &b = m_samples.back();
        if (b.time - a.time < 3 && QLineF(a.pos, b.pos).length() < 6 && now - b.time < 3) {
            m_samples.pop_back();
        }
    }
    m_samples.push_back({stabilize(last, elapsed, distance, settings.smoothness), now});
    while (m_samples.size() > MaxSamples) {
        dropFirst();
    }
    return true;
}

double Trail::padding(double thickness)
{
    // Maximum halo radius, speed scaling, soft edge and antialias margin.
    return std::ceil(9.5 * thickness * 1.1 * 1.25) + 2;
}

void Trail::commitNewPoints(int level)
{
    if (m_painted == m_samples.size()) {
        return;
    }
    if (level > 0) {
        const qsizetype joint = std::max<qsizetype>(0, m_painted - 1);
        const QPointF incoming = joint > 0 ? m_samples[joint].pos - m_samples[joint - 1].pos : QPointF();
        const auto batch = smoothNewPoints(m_samples.sliced(joint), level, incoming);
        m_samples.resize(joint);
        m_samples.append(batch);
        while (m_samples.size() > MaxSamples) {
            dropFirst();
        }
    }
    m_painted = m_samples.size();
}

Path Trail::path(double now, const Settings &settings)
{
    const double cutoff = now - settings.duration;
    expire(cutoff);
    if (!active()) {
        return {};
    }
    commitNewPoints(settings.smoothness);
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
    return points;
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
