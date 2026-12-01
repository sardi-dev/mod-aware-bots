/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_SKILL_GRANT_POLICY_H
#define AWARE_BOTS_SKILL_GRANT_POLICY_H

#include <cstddef>
#include <cstdint>
#include <vector>

// BT-810: the spells a profession grants with its skill value (Disenchant at Enchanting 1, the bandages of First Aid at 1, 40,
// 80 ..., the smelting spells of Mining) are learned by the core in Player::learnSkillRewardedSpells. The core calls it when a
// skill row is added and at every login, and stores those spells as dependent, so they never reach character_spell: a census
// of that table finds none, for real players too. It does not call it when a skill value rises on its own (crafting, gathering,
// bandages), so a bot that stays online for days misses a spell that unlocks at a higher value until its next login. These are
// the pure rules for asking again when a value passes an unlock threshold; BotSkillGrants.cpp holds the state and the call.
namespace SkillGrantPolicy
{
// How many unlock thresholds a skill value has reached; `thresholds` is sorted ascending. A threshold of 0 or 1 counts at
// value 1 (the value a freshly learned skill has).
inline std::size_t Reached(std::vector<std::uint32_t> const& thresholds, std::uint32_t value)
{
    std::size_t count = 0;
    for (std::uint32_t threshold : thresholds)
    {
        if (threshold > value)
            break;
        ++count;
    }
    return count;
}

// Ask the core again: the bot's skill reached a threshold it has not been asked about, or it was never asked in this process.
// `lastReached` is the count at the previous ask; the first ask of a bot and skill always goes (the login may have been before
// a rise, and the answer is cheap and idempotent).
inline bool NeedsAsk(bool askedBefore, std::size_t lastReached, std::size_t reachedNow)
{
    return !askedBefore || reachedNow > lastReached;
}
}  // namespace SkillGrantPolicy

#endif
