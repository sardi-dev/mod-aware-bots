/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "GearGap.h"

#include "Bag.h"
#include "GearGapPolicy.h"
#include "Item.h"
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

namespace
{
    // The audit slots in the core's order; the first thirteen are the core slots of the errand.
    constexpr uint8 AUDIT_SLOT_LIST[GearGap::AUDIT_SLOTS] = {
        EQUIPMENT_SLOT_HEAD, EQUIPMENT_SLOT_NECK, EQUIPMENT_SLOT_SHOULDERS, EQUIPMENT_SLOT_CHEST, EQUIPMENT_SLOT_WAIST,
        EQUIPMENT_SLOT_LEGS, EQUIPMENT_SLOT_FEET, EQUIPMENT_SLOT_WRISTS, EQUIPMENT_SLOT_HANDS, EQUIPMENT_SLOT_BACK,
        EQUIPMENT_SLOT_FINGER1, EQUIPMENT_SLOT_FINGER2, EQUIPMENT_SLOT_MAINHAND,
        EQUIPMENT_SLOT_OFFHAND, EQUIPMENT_SLOT_TRINKET1, EQUIPMENT_SLOT_TRINKET2 };
    constexpr uint32 CORE_SLOTS = 13;

    GearGapPolicy::SlotReading Read(Player* bot, uint8 slot)
    {
        GearGapPolicy::SlotReading reading;
        if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
        {
            reading.filled = true;
            ItemTemplate const* proto = item->GetTemplate();
            reading.requiredLevel = GearGapPolicy::EffectiveRequiredLevel(proto->RequiredLevel, proto->ItemLevel);
        }
        return reading;
    }
}

GearGap::Summary GearGap::Summarize(Player* bot)
{
    Summary summary;
    uint32 const level = bot->getLevel();
    for (uint8 slot : AUDIT_SLOT_LIST)
    {
        GearGapPolicy::SlotReading const reading = Read(bot, slot);
        if (reading.filled)
        {
            ++summary.filled;
            summary.levelGapSum += int64(level) - int64(reading.requiredLevel ? reading.requiredLevel : 1);
            if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                summary.wornItemLevelSum += item->GetTemplate()->ItemLevel;
        }
    }

    summary.bagCapacity = INVENTORY_SLOT_ITEM_END - INVENTORY_SLOT_ITEM_START;
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        if (!bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            ++summary.bagFreeSlots;
    for (uint8 slot = INVENTORY_SLOT_BAG_START; slot < INVENTORY_SLOT_BAG_END; ++slot)
        if (Bag* bag = static_cast<Bag*>(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot)))
        {
            summary.bagCapacity += bag->GetBagSize();
            summary.bagFreeSlots += bag->GetFreeSlots();
        }
    GearGapPolicy::SlotReading readings[AUDIT_SLOTS];
    for (uint32 i = 0; i < AUDIT_SLOTS; ++i)
        readings[i] = Read(bot, AUDIT_SLOT_LIST[i]);
    summary.gapSlots = GearGapPolicy::GapSlots(readings, AUDIT_SLOTS, level);
    return summary;
}

uint32 GearGap::ErrandGapSlots(Player* bot)
{
    GearGapPolicy::SlotReading readings[CORE_SLOTS];
    for (uint32 i = 0; i < CORE_SLOTS; ++i)
        readings[i] = Read(bot, AUDIT_SLOT_LIST[i]);
    return GearGapPolicy::ErrandGapSlots(GearGapPolicy::GapSlots(readings, CORE_SLOTS, bot->getLevel()),
                                         !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND));
}
