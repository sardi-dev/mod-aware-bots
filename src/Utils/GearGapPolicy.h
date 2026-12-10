/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GEAR_GAP_POLICY_H
#define AWARE_BOTS_GEAR_GAP_POLICY_H

#include <cstdint>

// Gear audit of 2026-12-06: random bots of level 30 to 49 wore 11 of 17 slots at item level 23 to 28. The item usage
// value says "bad equip" for an item that lands in an empty slot but scores zero for the bot's spec (a plain armor piece
// with no stat weights), and every gear check of the module counted only "equip" and "replace" as an upgrade, so an empty
// slot stayed empty next to a vendor that sold something for it. A piece in an empty slot is worth having over a bare
// slot, so the shared rules below count it.
namespace GearGapPolicy
{
// An item is an upgrade for the bot when the usage value says equip or replace, or when it says bad equip and the slot it
// would go into is empty. Shirts and tabards are no gear (callers filter them with IsGearSlotType).
constexpr bool IsUpgrade(bool equipOrReplace, bool badEquip, bool slotEmpty)
{
    return equipOrReplace || (badEquip && slotEmpty);
}

// Core inventory types of the slots the audit counts: every equipment slot except the shirt and the tabard.
constexpr uint32_t INVTYPE_BODY_SHIRT = 4;
constexpr uint32_t INVTYPE_TABARD_SLOT = 19;

constexpr bool IsGearSlotType(uint32_t inventoryType)
{
    return inventoryType != 0 && inventoryType != INVTYPE_BODY_SHIRT && inventoryType != INVTYPE_TABARD_SLOT;
}

// ---------------------------------------------------------------------------------------------------------------
// The gear errand (AiPlayerbot.GearErrand.Enable): a bot with empty or very poor slots makes a short shopping trip to a
// vendor of the town it stands in that sells an upgrade it can pay for with its gear budget (BotShopping::CountUpgradesAt),
// in the style of the other town errands (ErrandPolicy.h).
// ---------------------------------------------------------------------------------------------------------------

// An item is "very poor" for a bot that is this many levels or more above the item's required level (the owner's example
// of 2026-12-06: required level 15 or more below the bot).
constexpr uint32_t POOR_LEVEL_GAP = 15;
// Empty or very poor slots from which a bot goes shopping.
constexpr uint32_t ERRAND_MIN_GAP_SLOTS = 3;
// Under this level a bot is poor and its slots fill from quests; no errand.
constexpr uint32_t ERRAND_MIN_LEVEL = 10;
// The vendors of a town are looked at (their lists are not free to read) at most this often per bot, and after a shopping
// visit the bot does not go again for this long.
constexpr uint32_t SCAN_COOLDOWN_MS = 10 * 60 * 1000;
constexpr uint32_t VISIT_COOLDOWN_MS = 60 * 60 * 1000;
// Vendors read per scan, the nearest first.
constexpr uint32_t MAX_VENDORS_PER_SCAN = 4;

// A worn piece is very poor when the bot is POOR_LEVEL_GAP levels or more above its required level (0 counts as 1).
constexpr bool IsPoorItem(uint32_t botLevel, uint32_t itemRequiredLevel)
{
    uint32_t const required = itemRequiredLevel ? itemRequiredLevel : 1;
    return botLevel >= required + POOR_LEVEL_GAP;
}

// Many quest rewards and some drops carry no required level (Sylen, a level 60 priest, wore four of them at item level
// 35 to 52 on 2026-12-06). Counting them as level 1 made [GEARSTAT] report a far larger gap than the bots carry and sent
// the gear errand after pieces that were fine. Without a required level the level is estimated from the item level,
// piece by piece along the expansions' item level ranges.
constexpr uint32_t ClampLevel(int32_t level, int32_t low, int32_t high)
{
    return uint32_t(level < low ? low : (level > high ? high : level));
}

constexpr uint32_t EffectiveRequiredLevel(uint32_t requiredLevel, uint32_t itemLevel)
{
    if (requiredLevel)
        return requiredLevel;
    int32_t const ilvl = int32_t(itemLevel);
    if (ilvl <= 65)
        return ClampLevel(ilvl - 5, 1, 60);
    if (ilvl <= 115)
        return ClampLevel(58 + (ilvl - 80) * 12 / 35, 55, 70);
    if (ilvl <= 200)
        return ClampLevel(68 + (ilvl - 130) * 12 / 70, 66, 80);
    if (ilvl <= 350)
        return ClampLevel(80 + (ilvl - 272) * 5 / 74, 78, 85);
    return ClampLevel(85 + (ilvl - 364) * 5 / 99, 84, 90);
}

// One equipment slot as read from the bot.
struct SlotReading
{
    bool filled = false;
    uint32_t requiredLevel = 0;
};

// How many of the slots are empty or hold a very poor piece.
inline uint32_t GapSlots(SlotReading const* slots, uint32_t count, uint32_t botLevel)
{
    uint32_t gap = 0;
    for (uint32_t i = 0; i < count; ++i)
        if (!slots[i].filled || IsPoorItem(botLevel, slots[i].requiredLevel))
            ++gap;
    return gap;
}

constexpr bool ErrandWanted(bool enabled, uint32_t botLevel, uint32_t gapSlots)
{
    return enabled && botLevel >= ERRAND_MIN_LEVEL && gapSlots >= ERRAND_MIN_GAP_SLOTS;
}

// A bot with nothing in its main hand fights with its fists, and for a death knight (whose starting outfit holds no weapon)
// that also shuts the strikes: Plague Strike, Blood Strike, Heart Strike, Death Strike, Rune Strike, Obliterate, Frost Strike,
// Scourge Strike, Festering Strike and Soul Reaper all need an equipped melee weapon (SpellEquippedItems.dbc). On 2026-12-09
// 18 of 66 online death knight bots (14 of the 19 at level 55) had no main hand, and one empty slot is a single gap, short
// of ERRAND_MIN_GAP_SLOTS, so they never went shopping. An empty main hand therefore counts as enough gaps for the errand.
constexpr uint32_t ErrandGapSlots(uint32_t gapSlots, bool mainHandEmpty)
{
    return mainHandEmpty && gapSlots < ERRAND_MIN_GAP_SLOTS ? ERRAND_MIN_GAP_SLOTS : gapSlots;
}

// True when `thenMs` (0 = never) is at least `cooldownMs` before `nowMs`.
constexpr bool CooldownOver(uint32_t thenMs, uint32_t nowMs, uint32_t cooldownMs)
{
    return !thenMs || uint32_t(nowMs - thenMs) >= cooldownMs;
}
}  // namespace GearGapPolicy

#endif
