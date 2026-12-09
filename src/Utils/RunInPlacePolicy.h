/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * BT-955: the owner saw bots run in place as he came near (2026-12-08). Two shapes give that picture: a bot that keeps
 * launching new movements without getting anywhere (each launch restarts the run from the same spot), and a bot whose
 * movement flags stay set after its spline ended (the client keeps the run animation). StaleMovePolicy only watches long
 * walks and waits 15 s; this watch covers every out-of-combat movement and answers within seconds. Free of game types.
 * The restart case is logged only (what moves the bot is not known yet: follow, chase or an action); leftover flags are
 * cleared and sent.
 */

#ifndef AWARE_BOTS_RUN_IN_PLACE_POLICY_H
#define AWARE_BOTS_RUN_IN_PLACE_POLICY_H

#include <cstdint>

namespace RunInPlacePolicy
{
// Less than this from where the watch started counts as "in place".
constexpr float MOVE_YARDS = 2.0f;
// Restarts: this many movement launches (the first one counts) within WINDOW_MS without leaving MOVE_YARDS.
constexpr uint32_t WINDOW_MS = 6000;
constexpr unsigned MIN_LAUNCHES = 4;
// A short stop between two launches (a finished short move) keeps the watch; a longer one ends it.
constexpr uint32_t STILL_RESET_MS = 2000;
// Flags left over: moving flags with a finished spline for this long.
constexpr uint32_t LEFTOVER_MS = 3000;

enum class Kind
{
    None,
    Restarts,   // movement launches that go nowhere
    Leftover,   // moving flags with no running spline
};

struct Watch
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    uint32_t sinceMs = 0;      // 0 = not watching
    uint32_t splineId = 0;
    unsigned launches = 0;
    uint32_t leftoverSinceMs = 0;
    uint32_t stillSinceMs = 0;
};

inline Watch Start(float x, float y, float z, uint32_t now, uint32_t splineId, bool splineDone)
{
    Watch w;
    w.x = x;
    w.y = y;
    w.z = z;
    w.sinceMs = now;
    w.splineId = splineId;
    w.launches = splineDone ? 0 : 1;
    w.leftoverSinceMs = 0;
    return w;
}

// One reading per update. `moving`: the core's movement flags; `splineDone`: no spline runs; `splineId`: the id of the
// last launched spline. Returns what was found; the watch then starts over from here.
inline Kind Observe(Watch& w, float x, float y, float z, bool moving, bool splineDone, uint32_t splineId, uint32_t nowMs)
{
    uint32_t const now = nowMs ? nowMs : 1;
    if (!moving && splineDone)
    {
        // A finished short move: keep the count for a moment, the next launch may follow at once.
        if (!w.sinceMs)
            return Kind::None;
        if (!w.stillSinceMs)
            w.stillSinceMs = now;
        else if (now - w.stillSinceMs >= STILL_RESET_MS)
            w = Watch{};
        w.leftoverSinceMs = 0;
        return Kind::None;
    }
    w.stillSinceMs = 0;
    float const dx = x - w.x;
    float const dy = y - w.y;
    float const dz = z - w.z;
    if (!w.sinceMs || dx * dx + dy * dy + dz * dz > MOVE_YARDS * MOVE_YARDS)
    {
        w = Start(x, y, z, now, splineId, splineDone);
        if (moving && splineDone)
            w.leftoverSinceMs = now;
        return Kind::None;
    }
    if (now - w.sinceMs >= WINDOW_MS)
    {
        // The window is over: start a new one from here, keeping how long leftover flags have stood.
        uint32_t const leftoverSince = w.leftoverSinceMs;
        w = Start(x, y, z, now, splineId, splineDone || splineId == w.splineId);
        w.leftoverSinceMs = leftoverSince;
    }
    if (splineId != w.splineId)
    {
        w.splineId = splineId;
        ++w.launches;
    }
    if (moving && splineDone)
    {
        if (!w.leftoverSinceMs)
            w.leftoverSinceMs = now;
        else if (now - w.leftoverSinceMs >= LEFTOVER_MS)
        {
            w = Watch{};
            return Kind::Leftover;
        }
    }
    else
        w.leftoverSinceMs = 0;
    if (w.launches >= MIN_LAUNCHES)
    {
        w = Start(x, y, z, now, splineId, true);
        return Kind::Restarts;
    }
    return Kind::None;
}

inline char const* Name(Kind kind)
{
    switch (kind)
    {
        case Kind::Restarts:
            return "movement launches that go nowhere";
        case Kind::Leftover:
            return "moving flags with no running movement";
        default:
            return "none";
    }
}
}  // namespace RunInPlacePolicy

#endif
