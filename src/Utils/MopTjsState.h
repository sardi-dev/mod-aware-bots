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

struct State
{
    uint64_t addGuid[ADD_SLOTS] = {};
    uint32_t addAtMs[ADD_SLOTS] = {};
    uint32_t noteAtMs = 0;
    uint32_t avoidFailedAtMs = 0;
    uint32_t walkRefusedAtMs = 0;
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
}  // namespace MopTjsState

#endif
