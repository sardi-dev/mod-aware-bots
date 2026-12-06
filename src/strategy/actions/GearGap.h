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
}

#endif
