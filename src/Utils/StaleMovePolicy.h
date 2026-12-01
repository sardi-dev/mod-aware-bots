/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_STALE_MOVE_POLICY_H
#define AWARE_BOTS_STALE_MOVE_POLICY_H

#include <cstdint>

// BT-790: MoveFarTo lets a movement that is still running finish ("the bot is moving and its last target is more than
// 10 yd away: return true") and skips its stuck check for that tick. The core says a unit is moving while any of its
// movement flags is set, also after a spline that ended or was cut without clearing them (falling and ascending flags
// count too). Such a bot never moves again and MoveFarTo never looks at it: it stood still until the 180 s stillness
// watch ended the trip. A "movement" that has not changed the bot's position by MOVE_YARDS for STALE_MS is not one.
namespace StaleMovePolicy
{
constexpr float MOVE_YARDS = 2.0f;
constexpr uint32_t STALE_MS = 15 * 1000;

struct Watch
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    uint32_t sinceMs = 0;  // 0 = not watching
};

// One reading while the core reports the bot as moving. Returns true when the bot has not moved for STALE_MS; the watch
// then starts over from here.
inline bool Stale(Watch& watch, float x, float y, float z, uint32_t nowMs)
{
    float const dx = x - watch.x;
    float const dy = y - watch.y;
    float const dz = z - watch.z;
    if (!watch.sinceMs || dx * dx + dy * dy + dz * dz > MOVE_YARDS * MOVE_YARDS)
    {
        watch = Watch{x, y, z, nowMs ? nowMs : 1};
        return false;
    }
    if (nowMs - watch.sinceMs < STALE_MS)
        return false;
    watch = Watch{};
    return true;
}

// The bot is not moving by the core's flags: the next reading starts a new watch.
inline void NotMoving(Watch& watch)
{
    watch.sinceMs = 0;
}
}  // namespace StaleMovePolicy

#endif
