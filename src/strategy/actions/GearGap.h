/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Reads of the bot's gear that several systems share (quest hand-in order, the auction house buyer, the vendor buyer,
 * the gear errand and the [GEARSTAT] summary). The rules are in Utils/GearGapPolicy.h.
 */

#ifndef MOD_AWARE_BOTS_GEARGAP_H
#define MOD_AWARE_BOTS_GEARGAP_H

#include "Define.h"

class Player;
class PlayerbotAI;
struct ItemTemplate;

namespace GearGap
{
    // Armor or weapon that goes into a slot the audit counts (not a shirt, a tabard or a bag).
    bool IsGear(ItemTemplate const* proto);

    // True when a slot this item would go into holds nothing.
    bool SlotEmptyFor(PlayerbotAI* botAI, Player* bot, ItemTemplate const* proto);

    // The item is an upgrade for the bot: the usage value says equip or replace, or bad equip into an empty slot.
    // The caller has checked that the bot can use the item at all (level, class, skill).
    bool IsUpgrade(PlayerbotAI* botAI, Player* bot, ItemTemplate const* proto);

    // True when the bot can wear or wield the item now and it is an upgrade.
    bool IsUsableUpgrade(PlayerbotAI* botAI, Player* bot, ItemTemplate const* proto);

    // The sixteen slots the gear audit counts: every equipment slot except the shirt and the tabard.
    constexpr uint32 AUDIT_SLOTS = 16;

    struct Summary
    {
        uint32 filled = 0;          // slots with a piece in them
        int64 levelGapSum = 0;      // over the filled slots: bot level minus the piece's required level (a piece of 0 counts as 1)
        uint32 gapSlots = 0;        // empty slots and very poor pieces (GearGapPolicy::IsPoorItem), the audit slots
        uint64 wornItemLevelSum = 0; // over the filled slots: the pieces' item levels (the [GEARSTAT] average worn item level)
        uint32 bagCapacity = 0;      // backpack plus equipped bags (the gear realism audit, 2026-12-11)
        uint32 bagFreeSlots = 0;     // empty slots in the backpack and the equipped bags
    };

    // Reads the bot's equipment once.
    Summary Summarize(Player* bot);

    // Empty or very poor slots among the thirteen core slots (no off hand, no trinkets: those stay empty on purpose in many
    // builds), the count that sends a bot shopping (GearGapPolicy::ErrandWanted). An empty main hand counts as enough gaps
    // on its own (GearGapPolicy::ErrandGapSlots).
    uint32 ErrandGapSlots(Player* bot);
}

#endif
