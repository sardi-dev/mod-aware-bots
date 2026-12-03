#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>

namespace TransportWalkPolicy
{
struct ActiveStallWatch
{
    uint32_t wallProgress = 0;
    uint32_t activeProgress = 0;
    bool initialized = false;
};

// Observe resets of the wall-clock progress marker in the active clock's time domain.
inline bool Stalled(ActiveStallWatch& watch, uint32_t wallProgress, uint32_t wallNow, uint32_t activeNow,
                    bool useActiveTime, uint32_t limit)
{
    if (!useActiveTime)
    {
        watch.initialized = false;
        return uint32_t(wallNow - wallProgress) > limit;
    }
    if (!watch.initialized || watch.wallProgress != wallProgress)
    {
        watch = {wallProgress, activeNow, true};
        return false;
    }
    return uint32_t(activeNow - watch.activeProgress) > limit;
}

// Progress must be measured against a stable route point, even when movement looks ahead.
inline bool Improved(float best, float distance)
{
    return best < 0.0f || distance + 3.0f < best;
}

inline bool UseDockNode(bool alreadySelected, bool hasLandPoint, float landDistance, float reachedDistance)
{
    return alreadySelected || !hasLandPoint || landDistance < reachedDistance;
}
// BT-891: a boat dock or zeppelin tower node is the boarding point up on the platform. A bot that stands near it in 2D
// but on another level (the tower foot, the water under a pier) cannot walk straight at it: the navmesh has no point
// up there for a path from below, so every MoveTo ends at the foot and the bot paced there until the stall timer gave
// up (Gritake at the Orgrimmar tower for about 3 minutes; Vosnin 6 times at (1833.3,-4391.6,103.7) under the
// platform at z 135.3 in build 78). Such a bot walks the dock's own walk path (the tower ramp the travel graph
// recorded) point by point instead, and gives up after a short stall.
struct Point
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

constexpr float DOCK_FOOT_YARDS = 20.0f;      // near the dock in 2D...
constexpr float DOCK_LEVEL_YARDS = 12.0f;     // ... and this far above or below it: another level (kDockHeight)
constexpr float APPROACH_LEVEL_YARDS = 6.0f;  // a ramp point on the bot's own level (kPointReachedZ)
constexpr float APPROACH_REACH_YARDS = 40.0f; // the nearest ramp point the bot may start from
constexpr uint32_t APPROACH_STALL_MS = 30 * 1000;

inline bool OnAnotherLevelBelowDock(float dist2d, float dz)
{
    return dist2d <= DOCK_FOOT_YARDS && std::fabs(dz) > DOCK_LEVEL_YARDS;
}

// `path` runs toward the dock (its last point is at the dock). The index of the point the bot walks to next: the one
// after the nearest point on the bot's own level within reach, or the last one when the nearest is the last; -1 when
// no point of the path is on the bot's level within reach (the bot is not on the ramp: give up, do not pace).
inline int NextApproachPoint(std::vector<Point> const& path, Point bot)
{
    int best = -1;
    float bestD = 0.0f;
    for (size_t i = 0; i < path.size(); ++i)
    {
        Point const& p = path[i];
        if (std::fabs(p.z - bot.z) > APPROACH_LEVEL_YARDS)
            continue;
        float const d = std::sqrt((p.x - bot.x) * (p.x - bot.x) + (p.y - bot.y) * (p.y - bot.y) + (p.z - bot.z) * (p.z - bot.z));
        if (d > APPROACH_REACH_YARDS)
            continue;
        if (best < 0 || d < bestD)
        {
            best = int(i);
            bestD = d;
        }
    }
    if (best < 0)
        return -1;
    return std::min<int>(best + 1, int(path.size()) - 1);
}

// Of the dock's walk paths (each ending at the dock), the one with a point on the bot's own level nearest to it within
// reach; -1 when none has one.
inline int PickApproachPath(std::vector<std::vector<Point>> const& paths, Point bot)
{
    int best = -1;
    float bestD = 0.0f;
    for (size_t k = 0; k < paths.size(); ++k)
    {
        for (Point const& p : paths[k])
        {
            if (std::fabs(p.z - bot.z) > APPROACH_LEVEL_YARDS)
                continue;
            float const d = std::sqrt((p.x - bot.x) * (p.x - bot.x) + (p.y - bot.y) * (p.y - bot.y) + (p.z - bot.z) * (p.z - bot.z));
            if (d <= APPROACH_REACH_YARDS && (best < 0 || d < bestD))
            {
                best = int(k);
                bestD = d;
            }
        }
    }
    return best;
}

// The approach made progress when the bot's next point moved up the path (or it came below the dock); it stalls after
// APPROACH_STALL_MS without, also when no ramp point is on its level at all.
inline bool ApproachStalled(uint32_t progressMs, uint32_t nowMs)
{
    return uint32_t(nowMs - progressMs) > APPROACH_STALL_MS;
}
}
