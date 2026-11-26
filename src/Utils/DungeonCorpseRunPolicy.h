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
}
#endif
