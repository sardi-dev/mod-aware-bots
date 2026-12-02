#ifndef AWARE_BOTS_REACH_FALLBACK_POLICY_H
#define AWARE_BOTS_REACH_FALLBACK_POLICY_H

// BT-858 (BT-846): ReachCombatTo validated a path to the mark and MoveTo's own height search still refused the walk to the
// shortened end (Utgarde Keep, build 74: the tank in sight of its mark at 37.7 and 49.4 yd, four lines, a 45 s hold each).
// The bot then walks the points of the validated path itself, up to the first one inside the wanted distance. The rules
// that decide whether it may, which point it walks to, and the guard that keeps it from looping, are here.
#include <cmath>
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

// Where the walk ends: the first path point (not the start) within `wanted` yards of the target, cut on the segment before
// it at exactly `wanted` (the quadratic of BotShortenedPathEnd), so the bot stops inside the band and no closer than the
// distance asked for; points are about 4 yards apart and the uncut point could end that much nearer. `keep` is how many
// of the path's own points (0 .. keep - 1) belong to the walk; the end point comes after them. When the bot is already
// inside the band at the start of the segment, or no point is inside it, the point itself (the last one) is the end.
// keep is 0 when there is nothing to walk. P has x, y and z members (G3D::Vector3).
struct Cut
{
    size_t keep = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

template <class P>
inline float DistanceBetween(P const& a, P const& b)
{
    float const dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

template <class P>
inline Cut EndOfWalk(P const* points, size_t count, P const& target, float wanted)
{
    Cut cut;
    if (!points || count < 2)
        return cut;
    size_t i = 1;
    while (i < count - 1 && DistanceBetween(points[i], target) > wanted)
        ++i;
    P const& before = points[i - 1];
    P const& after = points[i];
    cut.keep = i;
    cut.x = after.x;
    cut.y = after.y;
    cut.z = after.z;
    if (DistanceBetween(before, target) <= wanted || DistanceBetween(after, target) > wanted)
        return cut;
    float const dx = after.x - before.x, dy = after.y - before.y, dz = after.z - before.z;
    float const ox = before.x - target.x, oy = before.y - target.y, oz = before.z - target.z;
    float const a = dx * dx + dy * dy + dz * dz;
    float const b = 2.0f * (dx * ox + dy * oy + dz * oz);
    float const c = ox * ox + oy * oy + oz * oz - wanted * wanted;
    float const disc = b * b - 4.0f * a * c;
    if (a <= 0.0f || disc < 0.0f)
        return cut;
    float t = (-b - std::sqrt(disc)) / (2.0f * a);
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    cut.x = before.x + dx * t;
    cut.y = before.y + dy * t;
    cut.z = before.z + dz * t;
    return cut;
}

struct Guard
{
    bool active = false;
    bool blocked = false;
    uint64_t target = 0;  // the target of the walk under way, or of the block
    uint32_t startedMs = 0;
    uint32_t blockedMs = 0;
    float startDistance = 0.0f;
};

enum class Decision
{
    START,    // walk the fallback path now
    WAIT,     // the last one is still under way: leave it alone
    BLOCKED,  // the last one did not bring the bot closer, or the path was refused: stay out for BLOCK_MS
};

// `distance` is the bot's distance to `target` now. Times are millisecond clock readings (wrap-safe differences). A walk
// or a block of another target, and a walk older than twice the progress window, say nothing about this one: a mark pulled
// later from where the last walk started must not be measured against that walk (BT-858 review).
inline Decision Decide(Guard& guard, uint32_t now, uint64_t target, float distance, bool moving)
{
    if (guard.blocked)
    {
        if (guard.target == target && now - guard.blockedMs < BLOCK_MS)
            return Decision::BLOCKED;
        guard.blocked = false;
    }
    if (guard.active)
    {
        uint32_t const elapsed = now - guard.startedMs;
        if (guard.target != target || elapsed >= 2 * PROGRESS_WINDOW_MS)
            guard.active = false;
        else if (elapsed < PROGRESS_WINDOW_MS && moving)
            return Decision::WAIT;
        else
        {
            guard.active = false;
            if (guard.startDistance - distance < MIN_PROGRESS_YARDS)
            {
                guard.blocked = true;
                guard.target = target;
                guard.blockedMs = now;
                return Decision::BLOCKED;
            }
        }
    }
    return Decision::START;
}

inline void Started(Guard& guard, uint32_t now, uint64_t target, float distance)
{
    guard.active = true;
    guard.target = target;
    guard.startedMs = now;
    guard.startDistance = distance;
}

// A path that was refused (water, a door, a gate) is not asked again for BLOCK_MS.
inline void Refused(Guard& guard, uint32_t now, uint64_t target)
{
    guard.active = false;
    guard.blocked = true;
    guard.target = target;
    guard.blockedMs = now;
}

// One line per target and LOG_MS.
constexpr bool LogDue(bool sameTarget, uint32_t lastMs, uint32_t now)
{
    return !sameTarget || lastMs == 0 || now - lastMs >= LOG_MS;
}
}  // namespace ReachFallbackPolicy

#endif
