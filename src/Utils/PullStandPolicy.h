/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Role sheet tank.md, "The pull": the tank checks the place it is about to pull from, not only the mark. The Underbog
 * proof run of build 68 (2026-11-30, map 546, pull 22 of the Wrathfin room) had the tank leave the group when the mark was
 * set at 27 yd, walk 20 yd into a room of patrols and sleepers and bring eleven elites on itself within 2 s, with no
 * [PULL] line before it. The walk-in is how the pull reaches a mark it does not see (a ledge, a rail: BT-143 walks to
 * melee reach), and the patrol hold (PatrolPullPolicy.h) only looked at the distance from the mark and from where the
 * tank stood at the start. This header holds the decisions: where the tank will stand, which creatures that stand wakes,
 * and what to do about it. Pure (free of game types, tests/ builds it): the caller reads the distances and the sight.
 */

#ifndef _PLAYERBOT_PULLSTANDPOLICY_H
#define _PLAYERBOT_PULLSTANDPOLICY_H

#include <cmath>

namespace PullStandPolicy
{
// A creature this close to the mark is part of its pack and comes with it (the same distance the patrol hold uses).
constexpr float PACK_YARDS = 10.0f;
// A creature wakes when the stand lies inside its aggro radius and it sees the stand; this much more counts, because a
// patrol steps a few yards between two readings and the tank does not stop on the exact spot.
constexpr float AGGRO_MARGIN_YARDS = 3.0f;
// The tank holds for a room that may clear (patrols walk on) at most this long per mark, then pulls the way it did before.
constexpr unsigned HOLD_CAP_SECONDS = 30;
// A stand nearer to the mark than this is no stand (the tank would stand in the mark).
constexpr float MIN_STAND_YARDS = 1.0f;

struct Point
{
    float x;
    float y;
};

// The distance from the mark at which the pull walk stops: the spell reach in sight, melee reach when the mark is out of
// sight (ReachPullAction). `reach` and `melee` are centre to centre distances the caller computed.
constexpr float StandDistance(bool markInSight, float reach, float melee)
{
    float const wanted = markInSight || reach < melee ? reach : melee;
    return wanted < MIN_STAND_YARDS ? MIN_STAND_YARDS : wanted;
}

// Where the walk ends: on the line from the mark to the tank, `standDistance` from the mark; the tank's own spot when it
// is already nearer than that (it does not walk back).
inline Point StandPoint(Point tank, Point mark, float standDistance)
{
    float const dx = tank.x - mark.x;
    float const dy = tank.y - mark.y;
    float const length = std::sqrt(dx * dx + dy * dy);
    if (length <= standDistance || length < 0.001f)
        return tank;
    float const scale = standDistance / length;
    return { mark.x + dx * scale, mark.y + dy * scale };
}

constexpr bool PackOfMark(float distanceToMark, bool boss)
{
    return !boss && distanceToMark <= PACK_YARDS;
}

// True when this creature, awake or asleep, wakes from the stand: not part of the mark's pack, inside its aggro radius plus
// the margin of the stand, and in sight of it.
constexpr bool WakesAtStand(float distanceToStand, float aggroRadius, bool seesStand, float distanceToMark, bool boss)
{
    return !PackOfMark(distanceToMark, boss) && seesStand && distanceToStand <= aggroRadius + AGGRO_MARGIN_YARDS;
}

enum class Step
{
    Go,        // walk to the stand and pull
    QuietSpot, // walk to a spot that sees the mark and wakes nobody, and pull from there
    Hold       // stand and wait for the room to clear
};

// `wakes`: creatures the stand wakes. `quietSpotFound`: a spot that sees the mark and wakes nobody has a short path.
// `heldSeconds`: since the first hold of this mark.
constexpr Step Decide(unsigned wakes, bool quietSpotFound, unsigned heldSeconds)
{
    if (wakes == 0)
        return Step::Go;
    if (quietSpotFound)
        return Step::QuietSpot;
    return heldSeconds >= HOLD_CAP_SECONDS ? Step::Go : Step::Hold;
}
}  // namespace PullStandPolicy

#endif
