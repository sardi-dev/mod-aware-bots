/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_ZERO_HEALTH_POLICY_H
#define AWARE_BOTS_ZERO_HEALTH_POLICY_H

#include <cstdint>

// A player that is alive at zero health looks like a corpse in the client (the frame says "Dead", the tooltip "Corpse"),
// cannot be healed back and walks on until something hits it. Death knight bots with Purgatory showed this on 2026-12-09
// (Heriela, Emen, Ackizz, Tzunash, Litlek and Selthas, all Blood, 23 core log lines "Unit::Kill: player was alive at
// zero health"); the writer of the zero is not known. The module reports the bot once with its auras and kills it at once,
// so it takes the normal dead-bot path (release, corpse run) instead of walking about as a ghost of itself.
namespace ZeroHealthPolicy
{
// Never repeat the report and the kill for one bot sooner than this, whatever the core answers.
constexpr uint32_t ACT_GAP_MS = 10 * 1000;

// The state the watchdog acts on. Spirit of Redemption keeps one health point, so it never reads as stuck.
constexpr bool Stuck(bool alive, uint32_t health)
{
    return alive && health == 0;
}

// True when `lastMs` (0 = never) is at least ACT_GAP_MS before `nowMs`; the millisecond clock wraps at 2^32.
constexpr bool Due(uint32_t lastMs, uint32_t nowMs)
{
    return !lastMs || uint32_t(nowMs - lastMs) >= ACT_GAP_MS;
}
}  // namespace ZeroHealthPolicy

#endif
