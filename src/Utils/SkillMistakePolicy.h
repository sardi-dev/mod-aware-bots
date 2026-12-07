/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#ifndef PLAYERBOTS_SKILL_MISTAKE_POLICY_H
#define PLAYERBOTS_SKILL_MISTAKE_POLICY_H

#include "BotSkillMath.h"
#include <cstdint>

namespace SkillMistakePolicy
{
using BotSkillMath::Tier;

enum class Kind : std::uint32_t
{
    INTERRUPT = 0x963ee407u
};

struct EpisodeKey
{
    std::uint32_t botGuid;
    std::uint64_t occurrence;
};

inline std::uint32_t StableRoll(EpisodeKey const& key, Kind kind)
{
    std::uint32_t const low = static_cast<std::uint32_t>(key.occurrence);
    std::uint32_t const high = static_cast<std::uint32_t>(key.occurrence >> 32);
    return BotSkillMath::Mix(key.botGuid ^ BotSkillMath::Mix(low) ^
                             BotSkillMath::Mix(high ^ static_cast<std::uint32_t>(kind)));
}

inline std::uint32_t MissPercent(Tier tier, Kind kind)
{
    if (kind != Kind::INTERRUPT || tier == Tier::EXPERT)
        return 0;
    return tier == Tier::GOOD ? 3 : 12;
}

inline bool Miss(bool enabled, Tier tier, Kind kind, EpisodeKey const& key)
{
    return enabled && StableRoll(key, kind) % 100 < MissPercent(tier, kind);
}
} // namespace SkillMistakePolicy
#endif
