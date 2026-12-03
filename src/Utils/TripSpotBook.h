/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_TRIP_SPOT_BOOK_H
#define AWARE_BOTS_TRIP_SPOT_BOOK_H

#include <array>
#include <cstddef>
#include <cstdint>

// BT-831: hand-in trips that start from a spot where the bot cannot walk. In the log after build 72, 210 of the 316
// trips that gave up (66 percent, by the yards left) ended where they began, within 30 yd: the bot stood on a ledge, a roof or in a pocket
// of the navmesh and no leg, route or cone step moved it. The quest retry book keeps one quest off for ten minutes, but
// the bot then took the next completed quest, whose ender lay elsewhere, from the same spot: 77 of the 316 give-ups (24
// percent) were at a spot where the same bot had ended a trip without moving before (Ocassa five trips from one ledge in
// Orgrimmar in 2 hours, Alauren four from one hill in Desolace). Each failed trip costs minutes of the bot's play and, for
// a far one, a count against an ender that was never at fault.
// The bot remembers the spots of its trips that ended without moving. After FAIL_LIMIT of them within SAME_SPOT_YARDS of
// each other it starts no hand-in trip from that spot for HOLD_MS (the quest clock, active time): the status draw gives it
// other work, which moves it. A hand-in that succeeds from a spot clears it. The clock is the quest clock, as the other
// quest trip rules read it. Pure; one book per bot.
namespace TripSpotBook
{
constexpr float SAME_SPOT_YARDS = 40.0f;
// A trip that ended within this distance of where it began did not move.
constexpr float NO_PROGRESS_YARDS = 30.0f;
constexpr uint32_t FAIL_LIMIT = 2;
constexpr uint32_t HOLD_MS = 10 * 60 * 1000;
constexpr std::size_t SLOTS = 4;

struct Spot
{
    uint32_t map = 0;
    float x = 0.0f;
    float y = 0.0f;
    uint32_t fails = 0;  // 0 = free slot
    uint32_t lastMs = 0;
};

// BT-892: walk goals that failed (a stall, refusals, standing still) and where the bot stood when they failed. The
// loop guard (LoopGuardPolicy.h) counts and holds them; they live here so one per-bot book keeps every spot and goal
// the bot should not walk into again soon. Their times are the wall clock (the owner watches wall time), unlike the
// trip start spots above, which use the quest clock.
constexpr std::size_t GOAL_SLOTS = 8;

struct Goal
{
    uint32_t map = 0;
    float spotX = 0.0f;  // where the bot stood when the goal failed
    float spotY = 0.0f;
    float x = 0.0f;      // the goal
    float y = 0.0f;
    float z = 0.0f;
    uint8_t kind = 0;    // LoopGuardPolicy::Kind of the last failure
    bool global = false; // held from anywhere (a route point or a dock); else only near the spot
    uint32_t fails = 0;  // failures in the current window (0 and holdMs 0 = free slot)
    uint32_t firstMs = 0;
    uint32_t lastMs = 0;
    uint32_t heldMs = 0;  // when the hold began, 0 = not held
    uint32_t holdMs = 0;  // the length of the current or last hold (doubles on a repeat)
};

// BT-897: where the loop guard last tripped (LoopGuardPolicy::NoteTripSpot), wall clock.
constexpr std::size_t GUARD_SPOT_SLOTS = 4;

struct GuardSpot
{
    uint32_t map = 0;
    float x = 0.0f;
    float y = 0.0f;
    uint32_t lastMs = 0;  // 0 = free slot
};

struct Book
{
    std::array<Spot, SLOTS> spots{};
    std::size_t next = 0;
    std::array<Goal, GOAL_SLOTS> goals{};
    std::array<GuardSpot, GUARD_SPOT_SLOTS> guardSpots{};
};

inline bool Near(Spot const& spot, uint32_t map, float x, float y)
{
    float const dx = spot.x - x;
    float const dy = spot.y - y;
    return spot.fails && spot.map == map && dx * dx + dy * dy <= SAME_SPOT_YARDS * SAME_SPOT_YARDS;
}

inline bool Fresh(Spot const& spot, uint32_t nowMs)
{
    return uint32_t(nowMs - spot.lastMs) < HOLD_MS;
}

// The trip began at (map, startX, startY) and ended at (endX, endY) on the same map: it did not get anywhere.
inline bool NoProgress(uint32_t startMap, float startX, float startY, uint32_t endMap, float endX, float endY)
{
    if (startMap != endMap)
        return false;
    float const dx = endX - startX;
    float const dy = endY - startY;
    return dx * dx + dy * dy < NO_PROGRESS_YARDS * NO_PROGRESS_YARDS;
}

// A trip from (map, x, y) ended without moving. True when this spot is held from now on (the caller logs it once).
inline bool NoteStationary(Book& book, uint32_t map, float x, float y, uint32_t nowMs)
{
    for (Spot& spot : book.spots)
    {
        if (!Near(spot, map, x, y))
            continue;
        spot.fails = Fresh(spot, nowMs) ? spot.fails + 1 : 1;
        spot.lastMs = nowMs ? nowMs : 1;
        return spot.fails == FAIL_LIMIT;
    }
    Spot& slot = book.spots[book.next];
    book.next = (book.next + 1) % SLOTS;
    slot = Spot{map, x, y, 1, nowMs ? nowMs : 1};
    return FAIL_LIMIT <= 1;
}

// True while no hand-in trip may start from here.
inline bool Held(Book const& book, uint32_t map, float x, float y, uint32_t nowMs)
{
    for (Spot const& spot : book.spots)
        if (Near(spot, map, x, y) && spot.fails >= FAIL_LIMIT && Fresh(spot, nowMs))
            return true;
    return false;
}

// A hand-in from here worked: the spot is no trap.
inline void Forget(Book& book, uint32_t map, float x, float y)
{
    for (Spot& spot : book.spots)
        if (Near(spot, map, x, y))
            spot = Spot{};
}
}  // namespace TripSpotBook

#endif
