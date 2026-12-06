/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "GearGap.h"

#include "GearGapPolicy.h"
#include "ItemVisitors.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"

#include <string>

namespace
{
    // The equipment slots an item of this inventory type can fill, in the order the core tries them; NULL_SLOT ends the list.
    // A one-hand weapon may also go into the off hand when the bot dual wields.
    void SlotsOf(Player* bot, ItemTemplate const* proto, uint8 (&slots)[2])
    {
        slots[0] = slots[1] = NULL_SLOT;
        switch (proto->InventoryType)
        {
            case INVTYPE_HEAD: slots[0] = EQUIPMENT_SLOT_HEAD; break;
            case INVTYPE_NECK: slots[0] = EQUIPMENT_SLOT_NECK; break;
            case INVTYPE_SHOULDERS: slots[0] = EQUIPMENT_SLOT_SHOULDERS; break;
            case INVTYPE_CHEST:
            case INVTYPE_ROBE: slots[0] = EQUIPMENT_SLOT_CHEST; break;
            case INVTYPE_WAIST: slots[0] = EQUIPMENT_SLOT_WAIST; break;
            case INVTYPE_LEGS: slots[0] = EQUIPMENT_SLOT_LEGS; break;
            case INVTYPE_FEET: slots[0] = EQUIPMENT_SLOT_FEET; break;
            case INVTYPE_WRISTS: slots[0] = EQUIPMENT_SLOT_WRISTS; break;
            case INVTYPE_HANDS: slots[0] = EQUIPMENT_SLOT_HANDS; break;
            case INVTYPE_CLOAK: slots[0] = EQUIPMENT_SLOT_BACK; break;
            case INVTYPE_FINGER:
                slots[0] = EQUIPMENT_SLOT_FINGER1;
                slots[1] = EQUIPMENT_SLOT_FINGER2;
                break;
            case INVTYPE_TRINKET:
                slots[0] = EQUIPMENT_SLOT_TRINKET1;
                slots[1] = EQUIPMENT_SLOT_TRINKET2;
                break;
            case INVTYPE_WEAPON:
                slots[0] = EQUIPMENT_SLOT_MAINHAND;
                if (bot->CanDualWield())
                    slots[1] = EQUIPMENT_SLOT_OFFHAND;
                break;
            case INVTYPE_RANGED:
            case INVTYPE_RANGEDRIGHT:
            case INVTYPE_2HWEAPON:
            case INVTYPE_WEAPONMAINHAND: slots[0] = EQUIPMENT_SLOT_MAINHAND; break;
            case INVTYPE_SHIELD:
            case INVTYPE_WEAPONOFFHAND:
            case INVTYPE_HOLDABLE: slots[0] = EQUIPMENT_SLOT_OFFHAND; break;
            default: break;
        }
    }
}

bool GearGap::IsGear(ItemTemplate const* proto)
{
    return proto && (proto->Class == ITEM_CLASS_ARMOR || proto->Class == ITEM_CLASS_WEAPON) &&
           GearGapPolicy::IsGearSlotType(proto->InventoryType);
}

bool GearGap::SlotEmptyFor(PlayerbotAI* /*botAI*/, Player* bot, ItemTemplate const* proto)
{
    uint8 slots[2];
    SlotsOf(bot, proto, slots);
    for (uint8 slot : slots)
        if (slot != NULL_SLOT && !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            return true;
    return false;
}

bool GearGap::IsUpgrade(PlayerbotAI* botAI, Player* bot, ItemTemplate const* proto)
{
    if (!IsGear(proto))
        return false;

    ItemUsage const usage =
        botAI->GetAiObjectContext()->GetValue<ItemUsage>("item usage", std::to_string(proto->ItemId))->Get();
    bool const equipOrReplace = usage == ITEM_USAGE_EQUIP || usage == ITEM_USAGE_REPLACE;
    bool const badEquip = usage == ITEM_USAGE_BAD_EQUIP;
    return GearGapPolicy::IsUpgrade(equipOrReplace, badEquip, badEquip && SlotEmptyFor(botAI, bot, proto));
}

bool GearGap::IsUsableUpgrade(PlayerbotAI* botAI, Player* bot, ItemTemplate const* proto)
{
    return IsGear(proto) && bot->CanUseItem(proto) == EQUIP_ERR_OK && IsUpgrade(botAI, bot, proto);
}
