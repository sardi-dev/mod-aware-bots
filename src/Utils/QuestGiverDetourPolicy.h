/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_QUEST_GIVER_DETOUR_POLICY_H
#define AWARE_BOTS_QUEST_GIVER_DETOUR_POLICY_H

#include <array>
#include <cstdint>

// BT-790: a quest trip's walk goes through the quest-giver detour first (an NPC or object within 80 yd that has a quest
// to take or hand in). The detour has no memory: when the giver stays "interesting" but a visit takes and hands in
// nothing (a reward that cannot be given, a quest the core refuses, a giver that cannot be reached), the bot walks to it
// or talks to it every few seconds for ever, and the trip's own walk is never called. In the 2026-12-01 log 22 percent
// of the "stood still" give-ups of hand-in trips stood within 3 yd of a quest giver (9 percent of the others), several
// bots at the same giver trip after trip. The detour now gives up on a giver after a few visits without a result, or
// after a minute of walking to it, and leaves it alone for a while. The decision is pure; the caller reads the clock
// (the quest clock, which only runs while the bot is active) and the visit result.
namespace QuestGiverDetourPolicy
{
// Visits to one giver that took or handed in nothing before the detour gives up on it.
constexpr uint32_t MAX_EMPTY_VISITS = 3;
// A walk to one giver (from the first pick) that lasts this long without a visit is not getting there.
constexpr uint32_t MAX_WALK_MS = 90 * 1000;
// A giver given up on is left alone this long (quest clock).
constexpr uint32_t BLOCK_MS = 10 * 60 * 1000;
constexpr std::size_t MAX_BLOCKED = 4;
// A pick this long after the last one is a new detour to the same giver, not the same walk going on.
constexpr uint32_t PICK_GAP_MS = 30 * 1000;
// Detour ticks one hand-in trip may spend on other givers. In a quest hub the per-giver limits still let the detour
// walk at one giver after another: on 2026-12-06 the "stood still" give-ups had spent 62 to 68 detour ticks (about
// 3 minutes) without the trip's own walk being called once and without moving.
constexpr uint32_t MAX_TRIP_DETOUR_TICKS = 20;

// Whether the detour may still take this tick from an active hand-in trip. The trip's own quest ender is always
// allowed, since handing in there is the trip's goal.
inline bool TripAllowsDetour(bool tripActive, uint32_t tripTicks, bool giverIsTripEnder)
{
    return !tripActive || giverIsTripEnder || tripTicks < MAX_TRIP_DETOUR_TICKS;
}

struct Blocked
{
    uint64_t key = 0;
    uint32_t untilMs = 0;
};

struct State
{
    uint64_t key = 0;       // the giver the detour is working on (0 = none)
    uint32_t startMs = 0;   // the first pick of this giver
    uint32_t lastMs = 0;    // the last pick or visit
    uint32_t emptyVisits = 0;
    std::array<Blocked, MAX_BLOCKED> blocked{};
    std::size_t nextSlot = 0;
};

inline bool Expired(uint32_t untilMs, uint32_t nowMs)
{
    return int32_t(nowMs - untilMs) >= 0;
}

// Whether the detour must leave this giver alone now.
inline bool IsBlocked(State const& state, uint64_t key, uint32_t nowMs)
{
    for (Blocked const& entry : state.blocked)
        if (entry.key == key && entry.untilMs && !Expired(entry.untilMs, nowMs))
            return true;
    return false;
}

inline void Block(State& state, uint64_t key, uint32_t nowMs)
{
    state.key = 0;
    state.emptyVisits = 0;
    uint32_t const until = nowMs + BLOCK_MS;
    for (Blocked& entry : state.blocked)
        if (entry.key == key)
        {
            entry.untilMs = until ? until : 1;
            return;
        }
    state.blocked[state.nextSlot] = Blocked{key, until ? until : 1};
    state.nextSlot = (state.nextSlot + 1) % MAX_BLOCKED;
}

inline void Follow(State& state, uint64_t key, uint32_t nowMs)
{
    if (state.key != key || nowMs - state.lastMs > PICK_GAP_MS)
    {
        state.key = key;
        state.startMs = nowMs ? nowMs : 1;
        state.emptyVisits = 0;
    }
    state.lastMs = nowMs;
}

// The detour picked this giver this tick (to walk to it or to talk to it). True when it has spent too long walking to it
// and the giver is blocked now: the caller skips the detour.
inline bool OnPick(State& state, uint64_t key, uint32_t nowMs)
{
    bool const same = state.key == key && nowMs - state.lastMs <= PICK_GAP_MS;
    Follow(state, key, nowMs);
    if (!same)
        return false;
    if (nowMs - state.startMs >= MAX_WALK_MS)
    {
        Block(state, key, nowMs);
        return true;
    }
    return false;
}

// The bot talked to the giver. progressed: it took a quest or handed one in. True when the giver is blocked now.
inline bool OnVisit(State& state, uint64_t key, uint32_t nowMs, bool progressed)
{
    if (progressed)
    {
        state.key = 0;
        state.emptyVisits = 0;
        return false;
    }
    Follow(state, key, nowMs);
    if (++state.emptyVisits >= MAX_EMPTY_VISITS)
    {
        Block(state, key, nowMs);
        return true;
    }
    return false;
}
}  // namespace QuestGiverDetourPolicy

#endif
