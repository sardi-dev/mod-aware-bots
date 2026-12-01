/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Role sheet tank.md: a bot far behind its leader whose formation place cannot be walked to walks to the leader. The
 * Slave Pens proof run of build 67 (2026-11-30, map 547) stopped on "group did not regroup": the healer stood 44 s at
 * 41 yd from the leader, out of combat, at full health and mana, with no [FOLLOW], [UNSTUCK] or [REGROUP] line. The follow
 * walks to a place behind the leader (a trail point or a fan spot, Formations.cpp) with an exact path, and that move
 * returns false without a word when the path to the place is refused (PathTypeIsWalkable, PrepareDoorPath), when the last
 * move is still running or when the same move was just sent. The earlier run's [UNSTUCK] line shows the way to the leader
 * itself was open (path_type=1) and its straight walk to the leader got the hunter moving after 17 s. The decision is pure
 * (free of game types, tests/ builds it): the caller reads the distances and the clock.
 */

#ifndef _PLAYERBOT_FOLLOWFALLBACKPOLICY_H
#define _PLAYERBOT_FOLLOWFALLBACKPOLICY_H

#include "FollowGapPolicy.h"

namespace FollowFallbackPolicy
{
// A bot nearer than this is in the group; the formation place is enough and a failed move is not worth a second try
// (the same distance the [FOLLOW] gap line uses).
constexpr float FAR_YARDS = FollowGapPolicy::FAR_YARDS;
// The second try stops this far from the leader: inside the formation, outside his own spot.
constexpr float ARRIVE_YARDS = 8.0f;
// A path search is not free and the engine ticks several times a second: one second try per this long.
constexpr unsigned RETRY_MS = 2000;
// One [FOLLOW] line per this long per bot while the second try is needed.
constexpr unsigned LOG_GAP_MS = 20000;

struct State
{
    unsigned tryAtMs = 0;
    unsigned loggedAtMs = 0;
};

// True when the follow should try the leader's own spot now: the move to the formation place did not start, the bot
// does not walk, and it is far from the leader. Taking the try records its time. nowMs is the server's millisecond
// clock (never 0 here; the unsigned difference survives its wrap).
constexpr bool Due(State& state, bool formationMoveStarted, bool botMoving, float leaderDistance, unsigned nowMs)
{
    if (formationMoveStarted || botMoving || leaderDistance <= FAR_YARDS)
        return false;
    if (state.tryAtMs != 0 && nowMs - state.tryAtMs < RETRY_MS)
        return false;
    state.tryAtMs = nowMs;
    return true;
}

constexpr bool LogDue(State& state, unsigned nowMs)
{
    if (state.loggedAtMs != 0 && nowMs - state.loggedAtMs < LOG_GAP_MS)
        return false;
    state.loggedAtMs = nowMs;
    return true;
}
}

#endif
