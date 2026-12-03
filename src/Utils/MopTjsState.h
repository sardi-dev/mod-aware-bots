#ifndef AWARE_BOTS_MOP_TJS_STATE_H
#define AWARE_BOTS_MOP_TJS_STATE_H

// The Temple of the Jade Serpent strategy's memory, one per bot, kept in PlayerbotAI. It was a thread_local map per
// concern, but a bot's tick runs on either map worker, so the holds only applied on the thread that wrote them and the
// maps were never pruned (review of 2026-12-02). Few slots and plain clock readings: no allocation, nothing to prune.
#include <cstddef>
#include <cstdint>

namespace MopTjsState
{
constexpr uint32_t ADD_HOLD_MS = 20000;       // an add whose walk was refused waits for the others this long
constexpr uint32_t WALK_BACKOFF_MS = 1000;    // no new path search this soon after a refused walk to an add
constexpr uint32_t NOTE_GAP_MS = 10000;       // between two living water state lines of one bot
constexpr size_t ADD_SLOTS = 8;

// BT-899: how far the bot's walk to the add it is after has come. The walk by path can end on a partial path next to the
// add (the fountains are platforms the navmesh does not join to the walkway), and the bot then hops half way again and again.
constexpr uint32_t HOP_MEMORY_MS = 60000;     // hops used on an add are remembered this long after the last one
constexpr uint32_t APPROACH_STALL_MS = 3000;  // no progress for this long: the walk is stuck
constexpr float APPROACH_PROGRESS_YARDS = 1.5f;  // nearer than the best distance so far by this much counts as progress

struct Approach
{
    uint64_t guid = 0;
    uint32_t sinceMs = 0;     // when the bot began to go for this add
    uint32_t bestAtMs = 0;    // when the best distance was reached (or the last straight hop was launched)
    float bestDistance = 0.0f;
    uint8_t hops = 0;         // straight hops launched for this add
};

struct State
{
    uint64_t addGuid[ADD_SLOTS] = {};
    uint32_t addAtMs[ADD_SLOTS] = {};
    uint32_t noteAtMs = 0;
    uint32_t avoidFailedAtMs = 0;
    uint32_t walkRefusedAtMs = 0;
    Approach approach;
    // Hops used per add, kept when the bot's pick moves to another add and back (BT-899 review: the count restarted).
    uint64_t hopGuid[ADD_SLOTS] = {};
    uint32_t hopAtMs[ADD_SLOTS] = {};
    uint8_t hopCount[ADD_SLOTS] = {};
};

constexpr bool WithinHold(uint32_t now, uint32_t atMs, uint32_t holdMs)
{
    return atMs != 0 && static_cast<int32_t>(now - atMs) < static_cast<int32_t>(holdMs);
}

// Remembers the add: its own slot, else a free or expired one, else the oldest.
inline void MarkAdd(State& state, uint64_t guid, uint32_t now)
{
    size_t slot = ADD_SLOTS;
    for (size_t i = 0; i < ADD_SLOTS; ++i)
        if (state.addGuid[i] == guid && state.addAtMs[i] != 0)
        {
            slot = i;
            break;
        }
    if (slot == ADD_SLOTS)
        for (size_t i = 0; i < ADD_SLOTS; ++i)
            if (!WithinHold(now, state.addAtMs[i], ADD_HOLD_MS))
            {
                slot = i;
                break;
            }
    if (slot == ADD_SLOTS)
    {
        slot = 0;
        for (size_t i = 1; i < ADD_SLOTS; ++i)
            if (static_cast<int32_t>(state.addAtMs[i] - state.addAtMs[slot]) < 0)
                slot = i;
    }
    state.addGuid[slot] = guid;
    state.addAtMs[slot] = now ? now : 1;
}

inline bool AddMarked(State const& state, uint64_t guid, uint32_t now)
{
    for (size_t i = 0; i < ADD_SLOTS; ++i)
        if (state.addGuid[i] == guid && WithinHold(now, state.addAtMs[i], ADD_HOLD_MS))
            return true;
    return false;
}

// True once per NOTE_GAP_MS, and then stamps the time.
inline bool NoteDue(State& state, uint32_t now)
{
    if (WithinHold(now, state.noteAtMs, NOTE_GAP_MS))
        return false;
    state.noteAtMs = now ? now : 1;
    return true;
}

inline void WalkRefused(State& state, uint32_t now) { state.walkRefusedAtMs = now ? now : 1; }
inline bool WalkBackedOff(State const& state, uint32_t now)
{
    return WithinHold(now, state.walkRefusedAtMs, WALK_BACKOFF_MS);
}

// Hops already used on the add, 0 once the memory of them has run out.
inline uint8_t HopsRemembered(State const& state, uint64_t guid, uint32_t now)
{
    for (size_t i = 0; i < ADD_SLOTS; ++i)
        if (state.hopGuid[i] == guid && WithinHold(now, state.hopAtMs[i], HOP_MEMORY_MS))
            return state.hopCount[i];
    return 0;
}

inline void RememberHops(State& state, uint64_t guid, uint8_t hops, uint32_t now)
{
    size_t slot = ADD_SLOTS;
    for (size_t i = 0; i < ADD_SLOTS && slot == ADD_SLOTS; ++i)
        if (state.hopGuid[i] == guid)
            slot = i;
    for (size_t i = 0; i < ADD_SLOTS && slot == ADD_SLOTS; ++i)
        if (!WithinHold(now, state.hopAtMs[i], HOP_MEMORY_MS))
            slot = i;
    if (slot == ADD_SLOTS)
    {
        slot = 0;
        for (size_t i = 1; i < ADD_SLOTS; ++i)
            if (static_cast<int32_t>(state.hopAtMs[i] - state.hopAtMs[slot]) < 0)
                slot = i;
    }
    state.hopGuid[slot] = guid;
    state.hopCount[slot] = hops;
    state.hopAtMs[slot] = now ? now : 1;
}

// The bot is going for the add `guid` and stands `distance` yards from it. True when the walk made no progress for
// APPROACH_STALL_MS. A different add starts a new record.
inline bool ApproachStalled(State& state, uint64_t guid, float distance, uint32_t now)
{
    uint32_t const stamp = now ? now : 1;
    Approach& approach = state.approach;
    if (approach.guid != guid)
    {
        approach = Approach{};
        approach.guid = guid;
        approach.sinceMs = stamp;
        approach.bestAtMs = stamp;
        approach.bestDistance = distance;
        approach.hops = HopsRemembered(state, guid, stamp);
        return false;
    }
    if (distance < approach.bestDistance - APPROACH_PROGRESS_YARDS)
    {
        approach.bestDistance = distance;
        approach.bestAtMs = stamp;
        return false;
    }
    return static_cast<int32_t>(stamp - approach.bestAtMs) >= static_cast<int32_t>(APPROACH_STALL_MS);
}

// A straight hop of stage `stage` was launched from `distance` (stages before it were skipped as too short): the next
// stall check waits a full window.
inline void ApproachHopped(State& state, int stage, float distance, uint32_t now)
{
    Approach& approach = state.approach;
    approach.hops = static_cast<uint8_t>(stage < 0 ? 1 : (stage > 254 ? 255 : stage + 1));
    approach.bestDistance = distance;
    approach.bestAtMs = now ? now : 1;
    if (approach.guid)
        RememberHops(state, approach.guid, approach.hops, now);
}

// The bot reached its add (in range): the record ends.
inline void ApproachEnded(State& state) { state.approach = Approach{}; }

// How long the bot has been going for this add, 0 when it is a different one.
inline uint32_t ApproachAgeMs(State const& state, uint64_t guid, uint32_t now)
{
    return state.approach.guid == guid && state.approach.sinceMs ? now - state.approach.sinceMs : 0;
}
}  // namespace MopTjsState

#endif
