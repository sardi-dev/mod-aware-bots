#ifndef AWARE_BOTS_REACH_FALLBACK_POLICY_H
#define AWARE_BOTS_REACH_FALLBACK_POLICY_H

// BT-858 (BT-846): ReachCombatTo validated a path to the mark and MoveTo's own height search still refused the walk to the
// shortened end (Utgarde Keep, build 74: the tank in sight of its mark at 37.7 and 49.4 yd, four lines, a 45 s hold each).
// The bot then walks the points of the validated path itself, up to the first one inside the wanted distance. The rules
// that decide whether it may, which point it walks to, and the guard that keeps it from looping, are here.
#include <cstddef>
#include <cstdint>

namespace ReachFallbackPolicy
{
constexpr uint32_t TYPE_NORMAL = 0x01;  // the core's PathType; a complete path carries no other bit
constexpr float MIN_PROGRESS_YARDS = 2.0f;
constexpr uint32_t PROGRESS_WINDOW_MS = 5000;
constexpr uint32_t BLOCK_MS = 20000;
constexpr uint32_t LOG_MS = 20000;

// A complete path only (no partial, shortcut or no-mesh path), that passed every walkability check, with no closed door
// and no water on the way.
constexpr bool PathAllowed(uint32_t type, bool gateOpen, bool crossesWater, bool blockedByDoor)
{
    return type == TYPE_NORMAL && gateOpen && !crossesWater && !blockedByDoor;
}

// The first path point (not the start) that is within `wanted` yards of the target, so the walk ends inside the band; the
// last point when none is (the path ends short of the band). -1 when there is no point to walk to.
inline int EndIndex(float const* distanceToTarget, size_t count, float wanted)
{
    if (!distanceToTarget || count < 2)
        return -1;
    for (size_t i = 1; i < count; ++i)
        if (distanceToTarget[i] <= wanted)
            return int(i);
    return int(count - 1);
}

struct Guard
{
    bool active = false;
    bool blocked = false;
    uint32_t startedMs = 0;
    uint32_t blockedMs = 0;
    float startDistance = 0.0f;
};

enum class Decision
{
    START,    // walk the fallback path now
    WAIT,     // the last one is still under way: leave it alone
    BLOCKED,  // the last one did not bring the bot closer: stay out for BLOCK_MS
};

// `distance` is the bot's distance to the target now. Times are millisecond clock readings (wrap-safe differences).
inline Decision Decide(Guard& guard, uint32_t now, float distance, bool moving)
{
    if (guard.blocked)
    {
        if (now - guard.blockedMs < BLOCK_MS)
            return Decision::BLOCKED;
        guard.blocked = false;
    }
    if (guard.active)
    {
        if (now - guard.startedMs < PROGRESS_WINDOW_MS && moving)
            return Decision::WAIT;
        guard.active = false;
        if (guard.startDistance - distance < MIN_PROGRESS_YARDS)
        {
            guard.blocked = true;
            guard.blockedMs = now;
            return Decision::BLOCKED;
        }
    }
    return Decision::START;
}

inline void Started(Guard& guard, uint32_t now, float distance)
{
    guard.active = true;
    guard.startedMs = now;
    guard.startDistance = distance;
}

// One line per target and LOG_MS.
constexpr bool LogDue(bool sameTarget, uint32_t lastMs, uint32_t now)
{
    return !sameTarget || lastMs == 0 || now - lastMs >= LOG_MS;
}
}  // namespace ReachFallbackPolicy

#endif
