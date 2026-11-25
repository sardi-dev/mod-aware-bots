#pragma once

#include <cstdint>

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
}
