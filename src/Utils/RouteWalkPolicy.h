/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_ROUTE_WALK_POLICY_H
#define AWARE_BOTS_ROUTE_WALK_POLICY_H

#include <cstddef>
#include <cstdint>

// BT-789: the walk along a travel-graph route (NewRpgRoamTransport, walking leg) sends the bot to a look-ahead point up
// to 60 yd on and, when the core refuses that path, to the current route point. The route points come from a graph made
// on older terrain: a point can lie off the navmesh or on another level, and the path to it then comes back with no
// route (or too long). The walk answered a refusal with nothing: the same two targets were tried every tick until the
// 120 s stall timer ended the trip ("the walk to the transport stalled"). In the 2026-12-01 log 637 walk stalls ended
// trips, 464 of them with the bot within 100 yd (142 within 30 yd) of the point it was sent to, and 31 percent of the
// stalls had the point 6 yd or more above or below the bot, which the "reached" test (4 yd, 6 yd of height) never
// accepts. A player who cannot reach a marker he is next to goes on to the next one. A point the bot is near and cannot
// path to is skipped after SKIP_AFTER_MS of refusals; a far one is left to the stall timer (the way there is closed).
namespace RouteWalkPolicy
{
constexpr uint32_t SKIP_AFTER_MS = 15 * 1000;
// Only a point this near (2D) is skipped: from farther away the refusal says the whole region is cut off.
constexpr float SKIP_NEAR_YARDS = 60.0f;

// BT-832: a skip that leaves the bot where it stood did not help. In the log after build 72 18 of 24 runs of consecutive
// skips never moved the bot 5 yd, and none of the 46 trips with a skip ended in a hand-in: every point near the bot was
// refused because the bot itself stood where no path starts (a ledge, a roof), and each skip gave the stall timer another
// 120 s. After MAX_STATIONARY_SKIPS skips from one spot the stall timer is left to end the trip.
constexpr float MOVED_YARDS = 5.0f;
constexpr uint32_t MAX_STATIONARY_SKIPS = 3;

struct Refusal
{
    std::size_t idx = 0;
    uint32_t sinceMs = 0;  // 0 = no refusal running
    uint32_t stationarySkips = 0;
    float anchorX = 0.0f;  // where the bot stood at the first skip of this spot
    float anchorY = 0.0f;
    bool anchored = false;
};

// The bot stands where it stood at the earlier skips (or this is the first): the skip counts toward the limit.
// False when the limit is spent.
inline bool CountStationary(Refusal& refusal, float botX, float botY)
{
    float const dx = botX - refusal.anchorX;
    float const dy = botY - refusal.anchorY;
    if (!refusal.anchored || dx * dx + dy * dy >= MOVED_YARDS * MOVED_YARDS)
    {
        refusal.anchored = true;
        refusal.anchorX = botX;
        refusal.anchorY = botY;
        refusal.stationarySkips = 1;
        return true;
    }
    if (refusal.stationarySkips >= MAX_STATIONARY_SKIPS)
        return false;
    ++refusal.stationarySkips;
    return true;
}

// The walk to the look-ahead point and to the current point 'idx' were both refused this tick. Returns true when the
// point should be skipped now (the caller moves on to idx + 1); the watch then starts over. With the bot's position
// (the overload below) the skips from one spot are limited.
inline bool SkipRefusedPoint(Refusal& refusal, std::size_t idx, float distance2d, bool hasNextWalkPoint, uint32_t nowMs,
                             bool tracksPosition, float botX, float botY)
{
    if (!refusal.sinceMs || refusal.idx != idx)
    {
        refusal.idx = idx;
        refusal.sinceMs = nowMs ? nowMs : 1;
        return false;
    }
    if (nowMs - refusal.sinceMs < SKIP_AFTER_MS)
        return false;
    if (!hasNextWalkPoint || distance2d > SKIP_NEAR_YARDS)
        return false;
    if (tracksPosition && !CountStationary(refusal, botX, botY))
        return false;
    refusal.idx = 0;
    refusal.sinceMs = 0;
    return true;
}

inline bool SkipRefusedPoint(Refusal& refusal, std::size_t idx, float distance2d, bool hasNextWalkPoint, uint32_t nowMs)
{
    return SkipRefusedPoint(refusal, idx, distance2d, hasNextWalkPoint, nowMs, false, 0.0f, 0.0f);
}

inline bool SkipRefusedPoint(Refusal& refusal, std::size_t idx, float distance2d, bool hasNextWalkPoint, uint32_t nowMs,
                             float botX, float botY)
{
    return SkipRefusedPoint(refusal, idx, distance2d, hasNextWalkPoint, nowMs, true, botX, botY);
}

// A walk was accepted: the refusals so far do not count.
inline void Accepted(Refusal& refusal)
{
    refusal = Refusal{};
}
}  // namespace RouteWalkPolicy

#endif
