#ifndef _PLAYERBOT_DUNGEONCORPSERUNPOLICY_H
#define _PLAYERBOT_DUNGEONCORPSERUNPOLICY_H

#include <cstdint>

namespace DungeonCorpseRunPolicy
{
// Only lack of progress is bounded: long routes may take as long as needed.
constexpr std::uint32_t STALL_SECONDS = 30 * 60;
constexpr float PROGRESS_YARDS = 10.0f;
// Moving back and forth counts as progress, so a whole run is also capped.
constexpr std::uint32_t MAX_RUN_SECONDS = 60 * 60;
constexpr bool Stalled(std::uint32_t secondsWithoutProgress, std::uint32_t secondsAsGhost = 0)
{
    return secondsWithoutProgress >= STALL_SECONDS || secondsAsGhost >= MAX_RUN_SECONDS;
}
constexpr bool MadeProgress(bool changedMap, float distance) { return changedMap || distance >= PROGRESS_YARDS; }

// B-0534 (2026-12-05): a ghost outside the instance its corpse lies in walks to the entrance and steps in. When the
// entrance refuses it (no raid group any more, a lock, a full instance) or no entrance or path is found at all, the ghost
// stood there doing nothing until the 30 minute stall rule (Terrace test bots, 12 minutes at the Veiled Stair
// graveyard). After a few refused entries, or this long without a way in, it takes the spirit healer instead and
// rejoins its group alive.
constexpr std::uint32_t MAX_ENTRANCE_TRIES = 4;
constexpr std::uint32_t NO_ROUTE_SECONDS = 90;
constexpr bool EntranceRefused(std::uint32_t entranceTries) { return entranceTries >= MAX_ENTRANCE_TRIES; }
constexpr bool NoRoute(std::uint32_t secondsWithoutRoute) { return secondsWithoutRoute >= NO_ROUTE_SECONDS; }
}
#endif
