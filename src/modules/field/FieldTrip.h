#pragma once

#include "FieldNavigation.h"
#include <algorithm>
#include <array>

namespace FieldTrip
{
constexpr size_t MAX_POINTS = 128;

struct Fix {
    FieldNavigation::Coordinate coordinate;
    uint32_t timestamp;
    int32_t elevation;
    bool hasElevation;
};

struct Point {
    static constexpr int32_t NO_ELEVATION = INT32_MIN;
    FieldNavigation::Coordinate coordinate;
    uint32_t timestamp;
    int32_t elevation;
    bool newSegment;
};

struct Stats {
    float distanceMeters = 0;
    float maximumMetersPerSecond = 0;
    uint32_t elevationGain = 0;
    uint32_t elevationLoss = 0;
};

class Recorder
{
  public:
    enum class State : uint8_t { Idle, Recording, Paused, Stopped };

    void start(uint64_t now, uint16_t interval, uint16_t movement, size_t capacity)
    {
        count = 0;
        totals = {};
        elapsed = 0;
        activeSince = now;
        minSeconds = std::max<uint16_t>(1, interval);
        minMeters = std::max<uint16_t>(3, movement);
        limit = std::clamp(capacity, size_t{1}, MAX_POINTS);
        state = State::Recording;
        segmentPending = true;
    }

    void pause(uint64_t now)
    {
        if (state != State::Recording)
            return;
        elapsed += now - activeSince;
        state = State::Paused;
    }

    void resume(uint64_t now)
    {
        if (state != State::Paused || count == limit)
            return;
        activeSince = now;
        segmentPending = true;
        state = State::Recording;
    }

    void stop(uint64_t now)
    {
        if (state == State::Idle)
            return;
        pause(now);
        state = State::Stopped;
    }

    bool record(const Fix &fix, uint64_t capturedAt)
    {
        if (state != State::Recording || count == limit || capturedAt < activeSince || !fix.coordinate.valid() ||
            fix.timestamp == 0)
            return false;
        const int32_t altitude =
            fix.hasElevation && fix.elevation >= -12000 && fix.elevation <= 25000 ? fix.elevation : Point::NO_ELEVATION;
        bool newSegment = segmentPending;
        if (count > 0) {
            const Point &last = track[count - 1];
            if (fix.timestamp <= last.timestamp)
                return false;
            const uint32_t dt = fix.timestamp - last.timestamp;
            newSegment |= dt > std::max<uint32_t>(180, minSeconds * 3U);
            if (!newSegment) {
                if (dt < minSeconds)
                    return false;
                const auto distance = FieldNavigation::guidance(last.coordinate, fix.coordinate).distanceMeters;
                const auto speed = distance / static_cast<float>(dt);
                if (distance < minMeters || speed > 85.0f)
                    return false;
                totals.distanceMeters += distance;
                totals.maximumMetersPerSecond = std::max(totals.maximumMetersPerSecond, speed);
                if (altitude != Point::NO_ELEVATION && last.elevation != Point::NO_ELEVATION) {
                    const auto delta = altitude - last.elevation;
                    if (delta >= 4)
                        totals.elevationGain += delta;
                    else if (delta <= -4)
                        totals.elevationLoss -= delta;
                }
            }
        }
        track[count++] = {fix.coordinate, fix.timestamp, altitude, newSegment};
        segmentPending = false;
        return true;
    }

    uint64_t elapsedMilliseconds(uint64_t now) const { return elapsed + (state == State::Recording ? now - activeSince : 0); }
    const Stats &stats() const { return totals; }
    const Point *points() const { return track.data(); }
    size_t size() const { return count; }
    State status() const { return state; }
    bool full() const { return count == limit; }

    void restore(Stats saved, uint64_t milliseconds)
    {
        count = 0;
        totals = saved;
        elapsed = milliseconds;
        state = State::Stopped;
    }

    bool restorePoint(const Point &point)
    {
        if (count == MAX_POINTS || !point.coordinate.valid() || point.timestamp == 0 ||
            (count == 0 ? !point.newSegment : point.timestamp <= track[count - 1].timestamp))
            return false;
        track[count++] = point;
        return true;
    }

  private:
    std::array<Point, MAX_POINTS> track{};
    size_t count = 0;
    size_t limit = MAX_POINTS;
    Stats totals{};
    uint64_t elapsed = 0;
    uint64_t activeSince = 0;
    uint16_t minSeconds = 0;
    uint16_t minMeters = 0;
    bool segmentPending = true;
    State state = State::Idle;
};
} // namespace FieldTrip
