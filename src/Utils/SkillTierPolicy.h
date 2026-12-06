/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_SKILL_TIER_POLICY_H
#define AWARE_BOTS_SKILL_TIER_POLICY_H

#include "BotSkillMath.h"

#include <atomic>
#include <cstdint>

// The tier a bot plays at once promotions exist (ADR 0037). A bot starts at the tier its GUID gives it (BotSkillMath.h);
// a promotion earned by real experience is stored for it, and the bot plays at the better of the two, never lower.
// Free of game types, so tests/ can run it.
namespace SkillTierPolicy
{
using BotSkillMath::Tier;

// The bot's saved values (RandomPlayerbotMgr events, one row each per bot).
constexpr char const* KEY_TIER = "skill_tier";  // value: CodeOf(promoted tier); missing for a bot that was never promoted

// A saved value of this module outlives the eight hours SetValue keeps one: ten years, which fits the column (INT).
constexpr std::uint32_t STORED_LIFETIME_SECONDS = 10u * 365u * 24u * 3600u;

constexpr std::uint32_t CODE_NONE = 0;

// 1 expert, 2 good, 3 casual: zero stays "nothing stored".
constexpr std::uint32_t CodeOf(Tier tier)
{
    return static_cast<std::uint32_t>(tier) + 1;
}

inline bool TierFromCode(std::uint32_t code, Tier& tier)
{
    if (code < CodeOf(Tier::EXPERT) || code > CodeOf(Tier::CASUAL))
        return false;

    tier = static_cast<Tier>(code - 1);
    return true;
}

// The better of two tiers (the enum counts down from expert).
constexpr Tier Better(Tier first, Tier second)
{
    return static_cast<std::uint8_t>(first) <= static_cast<std::uint8_t>(second) ? first : second;
}

// The tier a bot plays at: its seeded tier, or the stored one when that is better. A stored value that is not a code
// (damage in the table) counts as nothing.
inline Tier Effective(Tier seeded, std::uint32_t storedCode)
{
    Tier stored;
    return TierFromCode(storedCode, stored) ? Better(seeded, stored) : seeded;
}

// A promotion goes one step up, never down and never sideways.
constexpr bool IsPromotion(Tier from, Tier to)
{
    return static_cast<std::uint8_t>(to) < static_cast<std::uint8_t>(from);
}

constexpr Tier NextUp(Tier tier)
{
    return tier == Tier::CASUAL ? Tier::GOOD : Tier::EXPERT;
}

// The tier of one bot for the session, read once from its saved values (BotSkill.cpp) and kept on its PlayerbotAI, so the
// hundred-odd decisions that ask for it on every AI tick cost one atomic read. Written on the first ask and on a promotion
// (world thread) and read on the map threads.
struct Cache
{
    std::atomic<std::uint32_t> code{ CODE_NONE };  // CodeOf(tier), or CODE_NONE while nothing was read
};
}  // namespace SkillTierPolicy

#endif
