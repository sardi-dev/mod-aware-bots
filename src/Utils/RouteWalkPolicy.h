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

struct Refusal
{
    std::size_t idx = 0;
    uint32_t sinceMs = 0;  // 0 = no refusal running
};

// The walk to the look-ahead point and to the current point 'idx' were both refused this tick. Returns true when the
// point should be skipped now (the caller moves on to idx + 1); the watch then starts over.
inline bool SkipRefusedPoint(Refusal& refusal, std::size_t idx, float distance2d, bool hasNextWalkPoint, uint32_t nowMs)
{
    if (!refusal.sinceMs || refusal.idx != idx)
    {
        refusal = Refusal{idx, nowMs ? nowMs : 1};
        return false;
    }
    if (nowMs - refusal.sinceMs < SKIP_AFTER_MS)
        return false;
    if (!hasNextWalkPoint || distance2d > SKIP_NEAR_YARDS)
        return false;
    refusal = Refusal{};
    return true;
}

// A walk was accepted: the refusals so far do not count.
inline void Accepted(Refusal& refusal)
{
    refusal.sinceMs = 0;
}
}  // namespace RouteWalkPolicy

#endif
