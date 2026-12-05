/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_LOOP_GUARD_POLICY_H
#define AWARE_BOTS_LOOP_GUARD_POLICY_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "TripSpotBook.h"

// BT-892 (owner, 2026-12-02: "the bots should feel more human, they can be idle or moving here and there but not those
// crazy loops of minutes"). In the 17 hours of build 78 at 500 bots the walk layer logged 733 walk stalls, 34 dock walk
// stalls, 145 refused route points and 1143 "stood still" recoveries: about 5000 bot-minutes of a bot walking at a goal
// it could not reach. The same bot came back to the same spot for the same goal again and again: Vosnin stalled seven
// times in four hours on one Orgrimmar terrace at the same route point 55 yd below it, with seven different quests;
// Toravun stood still seven times at one spot in Stonetalon toward one destination; Koyith had a route point in
// Undercity refused twelve times.
// Owner decision 2026-12-03: when a bot cannot reach a walk goal, the walk ends, the bot idles briefly (stands or sits
// 30 s to 2 min, like a player thinking), then picks a different task; the failed goal is booked so it is not picked
// again soon.
// The guard counts the failures of one goal from about the same spot. A stall (no progress for the stall timer) or a
// stand-still recovery already cost minutes, so one trips it; refused walks are cheap and the route walk skips them, so
// it takes REFUSED_TRIP of them within WINDOW_MS. A tripped goal is held for HOLD_MS, doubled up to MAX_HOLD_MS when it
// trips again soon after its hold. A goal on the route itself (a stalled route point, a dock) is held from anywhere,
// because every route through it leads the bot back to the same spot; a destination the bot stood still toward is
// held only near the spot it stood at, since another road may reach it. The book is the bot's own TripSpotBook (one
// per bot, used on the bot's own map thread only). Pure.
namespace LoopGuardPolicy
{
enum class Kind : uint8_t
{
    WalkStall = 0,
    DockStall,
    TaxiStall,
    PortalStall,
    WalkRefused,
    StoodStill,
    // BT-925: a town errand's NPC or object (the auctioneer, a mailbox, a trainer) the bot did not reach in the errand's
    // time while it stood still. Held near the spot only (another road may reach it), one trips it.
    ErrandUnreached
};

constexpr float SPOT_YARDS = 10.0f;       // "about the same spot"
constexpr float GOAL_YARDS = 10.0f;       // the same goal, in 2D
constexpr float GOAL_Z = 8.0f;            // ... and on the same level (a tower foot and its top are two goals)
constexpr float HOLD_FROM_YARDS = 40.0f;  // a spot-bound hold covers this much around the spot
constexpr uint32_t REFUSED_TRIP = 3;
constexpr uint32_t WINDOW_MS = 30 * 60 * 1000;
constexpr uint32_t HOLD_MS = 30 * 60 * 1000;
constexpr uint32_t MAX_HOLD_MS = 2 * 60 * 60 * 1000;
constexpr uint32_t REPEAT_MS = 2 * 60 * 60 * 1000;  // a trip this soon after the last hold ended doubles the hold
constexpr uint32_t IDLE_MIN_MS = 30 * 1000;
constexpr uint32_t IDLE_MAX_MS = 2 * 60 * 1000;

inline char const* KindName(Kind kind)
{
    switch (kind)
    {
        case Kind::WalkStall: return "walk-stall";
        case Kind::DockStall: return "dock-walk-stall";
        case Kind::TaxiStall: return "taxi-walk-stall";
        case Kind::PortalStall: return "portal-walk-stall";
        case Kind::WalkRefused: return "walk-refused";
        case Kind::StoodStill: return "stood-still";
        case Kind::ErrandUnreached: return "errand-unreached";
    }
    return "unknown";
}

// The stall reasons of the route walk (NewRpgRoamTransport.cpp); anything else is a plain walk stall.
inline Kind KindOfStall(char const* why)
{
    if (why && !std::strcmp(why, "dock-walk-stall"))
        return Kind::DockStall;
    if (why && !std::strcmp(why, "taxi-walk-stall"))
        return Kind::TaxiStall;
    if (why && !std::strcmp(why, "portal-walk-stall"))
        return Kind::PortalStall;
    return Kind::WalkStall;
}

inline uint32_t TripCount(Kind kind)
{
    return kind == Kind::WalkRefused ? REFUSED_TRIP : 1;
}

inline bool HeldFromAnywhere(Kind kind)
{
    return kind != Kind::StoodStill && kind != Kind::ErrandUnreached;
}

inline bool Held(TripSpotBook::Goal const& goal, uint32_t nowMs)
{
    return goal.heldMs && uint32_t(nowMs - goal.heldMs) < goal.holdMs;
}

inline bool SameGoal(TripSpotBook::Goal const& goal, uint32_t map, float x, float y, float z)
{
    if (!goal.fails && !goal.holdMs)
        return false;
    float const dx = goal.x - x;
    float const dy = goal.y - y;
    return goal.map == map && dx * dx + dy * dy <= GOAL_YARDS * GOAL_YARDS && std::fabs(goal.z - z) <= GOAL_Z;
}

inline bool NearSpot(TripSpotBook::Goal const& goal, float x, float y, float yards)
{
    float const dx = goal.spotX - x;
    float const dy = goal.spotY - y;
    return dx * dx + dy * dy <= yards * yards;
}

struct Verdict
{
    bool tripped = false;      // end the task, idle, book the goal (the caller logs one line)
    bool alreadyHeld = false;  // the goal was held before this failure (a walk that began before the hold)
    uint32_t fails = 0;        // failures of this goal from this spot in the window, this one included
    uint32_t loopMs = 0;       // from the first failure in the window to now
    uint32_t holdMs = 0;       // how long the goal is held from now (0 when not tripped)
};

// The slot a new goal takes: a free one, else the oldest one neither held nor counting, else the oldest one not held,
// else the oldest one.
inline TripSpotBook::Goal& SlotFor(TripSpotBook::Book& book, uint32_t nowMs)
{
    auto rank = [nowMs](TripSpotBook::Goal const& goal) { return (Held(goal, nowMs) ? 2 : 0) + (goal.fails ? 1 : 0); };
    TripSpotBook::Goal* best = nullptr;
    for (TripSpotBook::Goal& goal : book.goals)
    {
        if (!goal.fails && !goal.holdMs)
            return goal;
        if (!best || rank(goal) < rank(*best) ||
            (rank(goal) == rank(*best) && uint32_t(nowMs - goal.lastMs) > uint32_t(nowMs - best->lastMs)))
            best = &goal;
    }
    return *best;
}

// The bot at (spotX, spotY) failed to walk to (goalX, goalY, goalZ) on `map`.
inline Verdict NoteFailure(TripSpotBook::Book& book, Kind kind, uint32_t map, float spotX, float spotY, float goalX,
                           float goalY, float goalZ, uint32_t nowMs)
{
    uint32_t const now = nowMs ? nowMs : 1;
    Verdict verdict;
    TripSpotBook::Goal* entry = nullptr;
    for (TripSpotBook::Goal& goal : book.goals)
    {
        if (!SameGoal(goal, map, goalX, goalY, goalZ))
            continue;
        if (Held(goal, now) && (goal.global || NearSpot(goal, spotX, spotY, HOLD_FROM_YARDS)))
        {
            // BT-892 follow-up (build 79, Iwald 11:44:23 and 12:50:50 "hold=0m held_before=1"): a walk that began
            // before the hold (or went at the goal by another road) failed again while it was held: the hold doubles
            // from now.
            goal.holdMs = std::min<uint32_t>(goal.holdMs * 2, MAX_HOLD_MS);
            goal.heldMs = now;
            goal.lastMs = now;
            verdict.tripped = true;
            verdict.alreadyHeld = true;
            verdict.fails = 1;
            verdict.holdMs = goal.holdMs;
            return verdict;
        }
        // A goal that was held from anywhere is the same loop from any spot: it keeps its slot, so a repeat doubles.
        if (goal.global || NearSpot(goal, spotX, spotY, SPOT_YARDS))
        {
            entry = &goal;
            break;
        }
    }
    if (!entry)
    {
        entry = &SlotFor(book, now);
        *entry = TripSpotBook::Goal{};
        entry->map = map;
        entry->spotX = spotX;
        entry->spotY = spotY;
    }
    entry->x = goalX;
    entry->y = goalY;
    entry->z = goalZ;
    entry->kind = uint8_t(kind);
    if (!entry->fails || uint32_t(now - entry->firstMs) >= WINDOW_MS)
    {
        entry->fails = 0;
        entry->firstMs = now;
    }
    ++entry->fails;
    entry->lastMs = now;
    verdict.fails = entry->fails;
    verdict.loopMs = uint32_t(now - entry->firstMs);
    if (entry->fails < TripCount(kind))
        return verdict;
    bool const repeat = entry->heldMs && entry->holdMs &&
                        uint32_t(now - entry->heldMs) < uint32_t(entry->holdMs + REPEAT_MS);
    entry->holdMs = repeat ? std::min<uint32_t>(entry->holdMs * 2, MAX_HOLD_MS) : HOLD_MS;
    entry->heldMs = now;
    entry->global = HeldFromAnywhere(kind);
    entry->fails = 0;
    verdict.tripped = true;
    verdict.holdMs = entry->holdMs;
    return verdict;
}

// BT-897 (build 79: Iwald stood at one spot in Dustwallow Marsh for over two hours; every trip booked a new camp,
// paused in place and stood still again 20 minutes later). A bot that trips the guard twice within STUCK_SPOT_MS from
// about the same spot, whatever the goals, cannot get away from that spot: the pause in place only keeps it there. It
// then gets the old recoveries instead: the stuck teleport when no real player can see it and its task may teleport
// (ADR 0017, BT-019; never on a quest trip, BT-210), else the old step aside to a reachable point 10 to 20 yd away.
// Refused walks do not count: the bot was moving.
constexpr uint32_t STUCK_SPOT_MS = 60 * 60 * 1000;
constexpr float STUCK_SPOT_YARDS = 10.0f;

enum class Recovery : uint8_t
{
    Pause,
    StepAside,
    UnseenTeleport
};

inline char const* RecoveryName(Recovery recovery)
{
    switch (recovery)
    {
        case Recovery::Pause: return "pause";
        case Recovery::StepAside: return "step-aside";
        case Recovery::UnseenTeleport: return "unstuck-teleport";
    }
    return "pause";
}

// BT-925 reviews (builds 81 and 82): when the errand time runs out before the bot reached its NPC or object, the target
// counts as unreached when the errand is at least ERRAND_STALL_MS old (an errand picked just before the status ran out
// was never tried), the bot is not sitting, eating or drinking, or on a break (a bot that sat down to eat stays seated
// until full and let the errand run out without trying the walk), and either it stands beyond interaction range, or its
// last full window of ERRAND_STALL_MS brought it less than ERRAND_STRETCH_YARDS nearer (pacing in place). The first
// review measured progress from the errand's start to its end, so a bot that walked 200 yd and then stuck in a navmesh
// pocket 21 yd from the auctioneer (Koyith) showed progress and nothing was noted; the last stretch is what counts. A
// window compares its own start and end, so a detour that goes away and comes back nearer is progress. The distance is
// sampled on the errand's own updates (the errand action already reads it), on the quest clock, so time the bot spends
// out of its activity share does not count as a stall; a gap of more than two windows between samples (a quest giver
// on the way) gives no verdict.
constexpr float ERRAND_STRETCH_YARDS = 2.0f;
constexpr uint32_t ERRAND_STALL_MS = 30 * 1000;

struct ErrandStretch
{
    uint32_t pickedMs = 0;       // quest clock when the errand was picked (0 = not started)
    float windowDist = -1.0f;    // distance at the start of the current window (-1 = no sample)
    uint32_t windowStartMs = 0;
    bool stalled = false;        // verdict of the last full window
};

inline uint32_t ErrandClock(uint32_t clockMs) { return clockMs ? clockMs : 1; }

// A new errand: its pick time and first distance (-1 when the target is not in sight yet).
inline void StartErrandStretch(ErrandStretch& stretch, float dist, uint32_t clockMs)
{
    stretch = ErrandStretch();
    stretch.pickedMs = ErrandClock(clockMs);
    if (dist >= 0.0f)
    {
        stretch.windowDist = dist;
        stretch.windowStartMs = stretch.pickedMs;
    }
}

// One sample of the distance to the errand target at `clockMs`; a full window gives its verdict and starts the next.
inline void NoteErrandDistance(ErrandStretch& stretch, float dist, uint32_t clockMs)
{
    if (dist < 0.0f)
        return;
    uint32_t const now = ErrandClock(clockMs);
    if (!stretch.pickedMs)
        stretch.pickedMs = now;
    if (stretch.windowDist < 0.0f || !stretch.windowStartMs)
    {
        stretch.windowDist = dist;
        stretch.windowStartMs = now;
        return;
    }
    uint32_t const span = now - stretch.windowStartMs;
    if (span < ERRAND_STALL_MS)
        return;
    stretch.stalled = span <= 2 * ERRAND_STALL_MS && stretch.windowDist - dist < ERRAND_STRETCH_YARDS;
    stretch.windowDist = dist;
    stretch.windowStartMs = now;
}

inline bool ErrandOldEnough(ErrandStretch const& stretch, uint32_t clockMs)
{
    return stretch.pickedMs && uint32_t(ErrandClock(clockMs) - stretch.pickedMs) >= ERRAND_STALL_MS;
}

inline bool ErrandUnreached(bool oldEnough, bool lastWindowStalled, bool beyondReach, bool moving, bool sitting,
                            bool recovering, bool onBreak)
{
    if (!oldEnough || sitting || recovering || onBreak)
        return false;
    return lastWindowStalled || (beyondReach && !moving);
}

inline bool CountsForSpot(Kind kind)
{
    return kind != Kind::WalkRefused;
}

// A guard trip at (x, y) on `map`. True when the bot already tripped it within STUCK_SPOT_MS from within
// STUCK_SPOT_YARDS of here (the caller then recovers instead of pausing).
inline bool NoteTripSpot(TripSpotBook::Book& book, uint32_t map, float x, float y, uint32_t nowMs)
{
    uint32_t const now = nowMs ? nowMs : 1;
    TripSpotBook::GuardSpot* oldest = nullptr;
    for (TripSpotBook::GuardSpot& spot : book.guardSpots)
    {
        float const dx = spot.x - x;
        float const dy = spot.y - y;
        if (spot.lastMs && spot.map == map && dx * dx + dy * dy <= STUCK_SPOT_YARDS * STUCK_SPOT_YARDS)
        {
            bool const again = uint32_t(now - spot.lastMs) < STUCK_SPOT_MS;
            spot.lastMs = now;
            return again;
        }
        if (!oldest || !spot.lastMs || (oldest->lastMs && uint32_t(now - spot.lastMs) > uint32_t(now - oldest->lastMs)))
            oldest = &spot;
    }
    *oldest = TripSpotBook::GuardSpot{map, x, y, now};
    return false;
}

// The stuck teleport may take this task: never a quest trip (BT-210) or an auction trip (bots reach the auction house by
// their own flight paths, owner rule), and only a bot that stands steady (alive, out of combat, not flying, riding a
// transport or a vehicle, or between maps).
inline bool TeleportAllowed(bool questTask, bool auctionTrip, bool steady)
{
    return !questTask && !auctionTrip && steady;
}

// `seen`: a real player can see the bot where it stands or where the teleport would land it.
inline Recovery ChooseRecovery(bool stuckHere, bool seen, bool teleportAllowed)
{
    if (!stuckHere)
        return Recovery::Pause;
    return seen || !teleportAllowed ? Recovery::StepAside : Recovery::UnseenTeleport;
}

// True while a walk from (botX, botY) to (x, y, z) on `map` would go at a booked goal.
inline bool GoalHeld(TripSpotBook::Book const& book, uint32_t map, float botX, float botY, float x, float y, float z,
                     uint32_t nowMs)
{
    for (TripSpotBook::Goal const& goal : book.goals)
        if (Held(goal, nowMs) && SameGoal(goal, map, x, y, z) &&
            (goal.global || NearSpot(goal, botX, botY, HOLD_FROM_YARDS)))
            return true;
    return false;
}

// True when any goal is held now (a cheap test before walking a route's points).
inline bool AnyHeld(TripSpotBook::Book const& book, uint32_t nowMs)
{
    for (TripSpotBook::Goal const& goal : book.goals)
        if (Held(goal, nowMs))
            return true;
    return false;
}

// How long the bot idles after a trip, from a random roll: 30 s to 2 min.
inline uint32_t IdleMs(uint32_t roll)
{
    return IDLE_MIN_MS + roll % (IDLE_MAX_MS - IDLE_MIN_MS + 1);
}

// Half of the pauses are spent sitting, the rest standing.
inline bool IdleSits(uint32_t roll)
{
    return (roll / 7) % 2 == 1;
}
}  // namespace LoopGuardPolicy

#endif
