/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_TIER_LINES_POLICY_H
#define AWARE_BOTS_TIER_LINES_POLICY_H

#include "BotSkillMath.h"
#include "TierLinesText.h"

#include <cstdint>
#include <string>

// When a bot speaks its hidden tier hint, which pool it draws from and how often (ADR 0037 point 3, BotTierLines.cpp). The
// hint is a line in natural chat, never a command or a label. Free of game types, so tests/ can run it.
namespace TierLinesPolicy
{
using BotSkillMath::Tier;

enum class Kind : std::uint8_t
{
    Join,        // the bot joined a group that has a human
    DuelAccept,  // the bot accepted a human's duel
    DuelWin,     // the bot won a duel against a human
    DuelLoss,    // the bot lost a duel against a human
    Promotion    // the bot mentions its promotion at the next human group
};

// Percent chances, before the personality's chattiness (BotVoice) where a line goes through it.
constexpr std::uint32_t JOIN_CHANCE_PERCENT = 60;
constexpr std::uint32_t DUEL_ACCEPT_CHANCE_PERCENT = 35;
constexpr std::uint32_t DUEL_RESULT_CHANCE_PERCENT = 40;
// One hint per bot and opponent in this time: a rematch stays quiet, and an accept line quiets the result line of a short duel.
constexpr std::uint32_t DUEL_HINT_COOLDOWN_MS = 60 * 1000;

// The chance of a line of this kind for a bot of this tier. An expert says nothing when it accepts a duel; the promotion line
// is the exception to the roll (it is said at the next human group).
constexpr std::uint32_t ChancePercent(Kind kind, Tier tier)
{
    switch (kind)
    {
        case Kind::Join: return JOIN_CHANCE_PERCENT;
        case Kind::DuelAccept: return tier == Tier::EXPERT ? 0 : DUEL_ACCEPT_CHANCE_PERCENT;
        case Kind::DuelWin:
        case Kind::DuelLoss: return DUEL_RESULT_CHANCE_PERCENT;
        case Kind::Promotion: return 100;
    }

    return 0;
}

// `roll` is 1 to 100.
constexpr bool Speaks(Kind kind, Tier tier, std::uint32_t roll)
{
    return roll >= 1 && roll <= ChancePercent(kind, tier);
}

// The last hint of this bot and opponent was long enough ago (or there was none). Millisecond clocks wrap: the difference is
// unsigned.
constexpr bool CooldownOver(bool hadHint, std::uint32_t lastMs, std::uint32_t nowMs, std::uint32_t cooldownMs)
{
    return !hadHint || static_cast<std::uint32_t>(nowMs - lastMs) >= cooldownMs;
}

constexpr char const* TierWord(Tier tier)
{
    return tier == Tier::EXPERT ? "expert" : tier == Tier::GOOD ? "good" : "casual";
}

// The text table name of the pool: "tier_join_casual", "tier_duel_accept_good", "tier_duel_win_expert", "tier_promo_good". A
// promotion is named by the tier the bot reached (good or expert); an expert has no duel accept pool. Empty for a pair
// without a pool.
inline std::string KeyOf(Kind kind, Tier tier)
{
    switch (kind)
    {
        case Kind::Join: return std::string("tier_join_") + TierWord(tier);
        case Kind::DuelAccept: return tier == Tier::EXPERT ? std::string() : std::string("tier_duel_accept_") + TierWord(tier);
        case Kind::DuelWin: return std::string("tier_duel_win_") + TierWord(tier);
        case Kind::DuelLoss: return std::string("tier_duel_loss_") + TierWord(tier);
        case Kind::Promotion: return tier == Tier::CASUAL ? std::string() : std::string("tier_promo_") + TierWord(tier);
    }

    return std::string();
}

// The lines in code for the same pair (used when the text table has none); an empty pool where KeyOf is empty.
inline TierLinesText::Pool FallbackPool(Kind kind, Tier tier)
{
    using namespace TierLinesText;
    switch (kind)
    {
        case Kind::Join:
            return tier == Tier::EXPERT ? JOIN_EXPERT_POOL : tier == Tier::GOOD ? JOIN_GOOD_POOL : JOIN_CASUAL_POOL;
        case Kind::DuelAccept:
            return tier == Tier::EXPERT ? Pool{ nullptr, 0 } : tier == Tier::GOOD ? ACCEPT_GOOD_POOL : ACCEPT_CASUAL_POOL;
        case Kind::DuelWin:
            return tier == Tier::EXPERT ? WIN_EXPERT_POOL : tier == Tier::GOOD ? WIN_GOOD_POOL : WIN_CASUAL_POOL;
        case Kind::DuelLoss:
            return tier == Tier::EXPERT ? LOSS_EXPERT_POOL : tier == Tier::GOOD ? LOSS_GOOD_POOL : LOSS_CASUAL_POOL;
        case Kind::Promotion:
            return tier == Tier::EXPERT ? PROMO_EXPERT_POOL : tier == Tier::GOOD ? PROMO_GOOD_POOL : Pool{ nullptr, 0 };
    }

    return Pool{ nullptr, 0 };
}

// The line of the pool at `pick` (any number: it wraps); empty for an empty pool.
inline std::string LineOf(TierLinesText::Pool const& pool, std::uint32_t pick)
{
    return pool.count ? std::string(pool.lines[pick % pool.count]) : std::string();
}

// The text table name and the lines in code of the decline a bot says when it turns down a tank or healer role for a player's
// dungeon group (OwnerGroupRoles): no word of the tier in them.
constexpr char const* DECLINE_ROLE_KEY = "tier_decline_role";

inline std::string DeclineRoleLine(std::uint32_t pick)
{
    return LineOf(TierLinesText::DECLINE_ROLE_POOL, pick);
}
}  // namespace TierLinesPolicy

#endif
