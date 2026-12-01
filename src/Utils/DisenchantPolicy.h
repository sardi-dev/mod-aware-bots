/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_DISENCHANT_POLICY_H
#define AWARE_BOTS_DISENCHANT_POLICY_H

#include <cstdint>

// BT-780 (ADR 0016 and 0017): an Enchanting bot gets its dust the way a player does, by disenchanting gear it owns and has no
// use for, and the dust feeds its recipes or the auction house. Nothing is handed out: the core takes the item and rolls the
// loot. These are the pure rules; the item facts come from BotSale (what the vendor trip would sell anyway, with every
// protection of that trip applied) and the core's own item data (BotDisenchant.cpp).
namespace DisenchantPolicy
{
// The Disenchant spell (SkillLineAbility.dbc: Enchanting, learned with the profession at skill 1).
constexpr std::uint32_t SPELL = 13262;
constexpr std::uint32_t ENCHANTING = 333;

// The core's own "cannot be disenchanted" marker in the item data.
constexpr std::uint32_t NEVER = 0xFFFFFFFFu;

constexpr std::uint32_t QUALITY_UNCOMMON = 2;
constexpr std::uint32_t QUALITY_RARE = 3;
constexpr std::uint32_t QUALITY_EPIC = 4;

struct Facts
{
    bool weaponOrArmor = false;
    std::uint32_t quality = 0;
    bool hasDisenchantLoot = false;       // the item data names a disenchant loot table
    std::uint32_t requiredSkill = 0;      // Enchanting skill the item's level asks (ItemDisenchantLoot.dbc), NEVER for none
    bool soulbound = false;
    bool vendorTripWouldSell = false;     // BotSale::SelectItemsToSell lists it: unused, unprotected, no usage veto
};

// The core's rules (Spell::CheckCast, SPELL_EFFECT_DISENCHANT): weapons and armor of quality uncommon to epic with a loot
// table, and an Enchanting skill value that reaches what the item's level asks. A skill-up is not part of it (there is none).
constexpr bool CoreAllows(Facts const& item, std::uint32_t enchantingSkill)
{
    return item.weaponOrArmor && item.quality >= QUALITY_UNCOMMON && item.quality <= QUALITY_EPIC && item.hasDisenchantLoot &&
           item.requiredSkill != NEVER && enchantingSkill >= item.requiredSkill;
}

// What the bot disenchants: an item the vendor trip would sell anyway that the core lets it disenchant, and that is either
// soulbound (nobody can buy it at the auction house, the vendor price is all it is worth) or only uncommon (its vendor price
// is small). A tradable rare or epic is left to the vendor trip and the auction listing.
constexpr bool Worth(Facts const& item, std::uint32_t enchantingSkill)
{
    return item.vendorTripWouldSell && CoreAllows(item, enchantingSkill) &&
           (item.soulbound || item.quality == QUALITY_UNCOMMON);
}

// How the bot orders what it disenchants: the item it needs the least skill for first, so a low skill makes some progress
// before it meets what it cannot do; then the lower quality.
constexpr bool Before(Facts const& a, Facts const& b)
{
    return a.requiredSkill != b.requiredSkill ? a.requiredSkill < b.requiredSkill : a.quality < b.quality;
}

// Timing. A bot looks at its bags at most this often; it disenchants at most this many items in one run and starts the next run
// no sooner than the gap after the last, so 322 enchanters do not empty their bags in a minute.
constexpr std::uint32_t CHECK_GAP_MS = 90 * 1000;
constexpr std::uint32_t RUN_MAX_CASTS = 8;
constexpr std::uint32_t RUN_GAP_MS = 5 * 60 * 1000;
constexpr std::uint32_t RUN_MAX_FAILED = 3;

constexpr std::uint32_t ElapsedMs(std::uint32_t sinceMs, std::uint32_t nowMs) { return nowMs - sinceMs; }

constexpr bool MayLook(bool lookedBefore, std::uint32_t lastLookMs, std::uint32_t nowMs)
{
    return !lookedBefore || ElapsedMs(lastLookMs, nowMs) >= CHECK_GAP_MS;
}

// A new run may start when the bot never ran or the gap since the end of the last one has passed; a run in progress goes on
// until its casts or failures run out.
constexpr bool MayStartRun(bool ranBefore, std::uint32_t lastRunEndMs, std::uint32_t nowMs)
{
    return !ranBefore || ElapsedMs(lastRunEndMs, nowMs) >= RUN_GAP_MS;
}

constexpr bool RunMayContinue(std::uint32_t casts, std::uint32_t failed)
{
    return casts < RUN_MAX_CASTS && failed < RUN_MAX_FAILED;
}
}  // namespace DisenchantPolicy

#endif
