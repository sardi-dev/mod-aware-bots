/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * BT-780: see BotDisenchant.h.
 */

#include "BotDisenchant.h"

#include "BotGuid.h"
#include "BotSale.h"
#include "Config.h"
#include "DisenchantPolicy.h"
#include "Event.h"
#include "Item.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"
#include "Timer.h"
#include "WorldSession.h"

#include <mutex>
#include <unordered_map>

namespace
{
    struct RunState
    {
        bool lookedBefore = false;
        uint32 lastLookMs = 0;
        bool ranBefore = false;
        uint32 lastRunEndMs = 0;
        bool inRun = false;
        uint32 runCasts = 0;
        uint32 runFailed = 0;
        uint32 runItems = 0;
        uint64 candidate = 0;
        uint32 candidateAtMs = 0;
        bool triedLearn = false;
        bool noSpell = false;
        uint32 noSpellAtMs = 0;
    };

    constexpr uint32 CANDIDATE_CACHE_MS = 1500;
    constexpr uint32 NO_SPELL_RETRY_MS = 30 * 60 * 1000;

    std::mutex sLock;
    std::unordered_map<uint64, RunState> sRuns;

    template <typename Visitor>
    void ForEachBagItem(Player* bot, Visitor visit)
    {
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            if (Item* item = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
                visit(item);

        for (uint8 bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
            if (Bag* bag = static_cast<Bag*>(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bagSlot)))
                for (uint32 i = 0; i < bag->GetBagSize(); ++i)
                    if (Item* item = bag->GetItemByPos(i))
                        visit(item);
    }

    DisenchantPolicy::Facts FactsOf(Item* item, bool vendorTripWouldSell)
    {
        ItemTemplate const* proto = item->GetTemplate();
        DisenchantPolicy::Facts facts;
        facts.weaponOrArmor = proto->Class == ITEM_CLASS_WEAPON || proto->Class == ITEM_CLASS_ARMOR;
        facts.quality = proto->Quality;
        facts.hasDisenchantLoot = proto->DisenchantID != 0;
        facts.requiredSkill = proto->RequiredDisenchantSkill;
        facts.soulbound = item->IsSoulBound();
        facts.vendorTripWouldSell = vendorTripWouldSell;
        return facts;
    }

    // A cheap look first: no weapon or armor of uncommon quality or better with a disenchant table, no need to ask the vendor
    // trip what it would sell.
    bool HasGearToLookAt(Player* bot)
    {
        bool found = false;
        ForEachBagItem(bot, [&](Item* item)
        {
            if (found)
                return;
            ItemTemplate const* proto = item->GetTemplate();
            found = (proto->Class == ITEM_CLASS_WEAPON || proto->Class == ITEM_CLASS_ARMOR) &&
                    proto->Quality >= DisenchantPolicy::QUALITY_UNCOMMON && proto->DisenchantID;
        });
        return found;
    }
}

bool BotDisenchant::Enabled()
{
    static bool const enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.RandomBotsDisenchant", false);
    return enabled;
}

bool BotDisenchant::LootOpen(Player* bot)
{
    return BotGuid(bot->GetLootGUID()).IsItem();
}

Item* BotDisenchant::FindCandidate(PlayerbotAI* botAI, Player* bot)
{
    if (!Enabled() || !sRandomPlayerbotMgr->IsRandomBot(bot) || !bot->HasSkill(DisenchantPolicy::ENCHANTING))
        return nullptr;

    uint32 const now = getMSTime();
    {
        std::lock_guard<std::mutex> guard(sLock);
        RunState& state = sRuns[bot->GetGUID()];
        if (state.noSpell && DisenchantPolicy::ElapsedMs(state.noSpellAtMs, now) < NO_SPELL_RETRY_MS)
            return nullptr;
        if (state.candidate && DisenchantPolicy::ElapsedMs(state.candidateAtMs, now) < CANDIDATE_CACHE_MS)
            return bot->GetItemByGuid(state.candidate);
        if (!DisenchantPolicy::MayLook(state.lookedBefore, state.lastLookMs, now))
            return nullptr;
        // Between runs the bot waits; inside a run it goes on until its casts or failures run out.
        if (!state.inRun && !DisenchantPolicy::MayStartRun(state.ranBefore, state.lastRunEndMs, now))
            return nullptr;
        state.lookedBefore = true;
        state.lastLookMs = now;
    }

    // Disenchant comes with the profession (SkillLineAbility.dbc: learned at skill 1). The profession's rewarded spells are
    // asked for once if the bot does not have it; if it still does not, it looks again in half an hour.
    if (!bot->HasSpell(DisenchantPolicy::SPELL))
    {
        bool tried;
        {
            std::lock_guard<std::mutex> guard(sLock);
            tried = sRuns[bot->GetGUID()].triedLearn;
            sRuns[bot->GetGUID()].triedLearn = true;
        }
        if (!tried)
            bot->learnSkillRewardedSpells(DisenchantPolicy::ENCHANTING, bot->GetPureSkillValue(DisenchantPolicy::ENCHANTING));
        if (!bot->HasSpell(DisenchantPolicy::SPELL))
        {
            std::lock_guard<std::mutex> guard(sLock);
            RunState& state = sRuns[bot->GetGUID()];
            state.noSpell = true;
            state.noSpellAtMs = now;
            return nullptr;
        }
    }

    {
        std::lock_guard<std::mutex> guard(sLock);
        sRuns[bot->GetGUID()].noSpell = false;
    }

    if (!HasGearToLookAt(bot))
        return nullptr;

    uint32 const skill = bot->GetSkillValue(DisenchantPolicy::ENCHANTING);
    Item* best = nullptr;
    DisenchantPolicy::Facts bestFacts;
    for (Item* item : BotSale::SelectItemsToSell(botAI, bot))
    {
        DisenchantPolicy::Facts const facts = FactsOf(item, true);
        if (!DisenchantPolicy::Worth(facts, skill))
            continue;
        if (!best || DisenchantPolicy::Before(facts, bestFacts))
        {
            best = item;
            bestFacts = facts;
        }
    }

    std::lock_guard<std::mutex> guard(sLock);
    RunState& state = sRuns[bot->GetGUID()];
    state.candidate = best ? uint64(best->GetGUID()) : 0;
    state.candidateAtMs = now;
    if (!best && state.inRun)
    {
        state.inRun = false;
        state.ranBefore = true;
        state.lastRunEndMs = now;
    }
    return best;
}

void BotDisenchant::NoteCast(Player* bot, bool started)
{
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> guard(sLock);
    RunState& state = sRuns[bot->GetGUID()];
    state.candidate = 0;
    if (!state.inRun)
    {
        state.inRun = true;
        state.runCasts = state.runFailed = state.runItems = 0;
    }

    if (started)
        ++state.runCasts;
    else
        ++state.runFailed;

    if (!DisenchantPolicy::RunMayContinue(state.runCasts, state.runFailed))
    {
        SF_LOG_INFO("playerbots", "[DISENCHANT] bot=%s run ends: casts=%u failed=%u items=%u", bot->GetName().c_str(),
                    state.runCasts, state.runFailed, state.runItems);
        state.inRun = false;
        state.ranBefore = true;
        state.lastRunEndMs = now;
    }
}

void BotDisenchant::NoteLoot(Player* bot, uint32 items)
{
    std::lock_guard<std::mutex> guard(sLock);
    sRuns[bot->GetGUID()].runItems += items;
}

bool DisenchantJunkAction::Execute(Event /*event*/)
{
    // The cast finished: the loot of the item is open. Take all of it, as the gathering action does for a node.
    BotGuid const lootGuid(bot->GetLootGUID());
    if (lootGuid.IsItem())
    {
        uint32 stored = 0;
        if (Item* source = bot->GetItemByGuid(lootGuid))
        {
            Loot& loot = source->loot;
            uint32 const maxSlot = loot.GetMaxSlotInLootFor(bot);
            for (uint32 slot = 0; slot < maxSlot; ++slot)
                if (loot.LootItemInSlot(slot, bot))
                {
                    bot->StoreLootItem(uint8(slot), &loot);
                    ++stored;
                }
        }
        bot->GetSession()->DoLootRelease(lootGuid);
        BotDisenchant::NoteLoot(bot, stored);
        return true;
    }

    Item* item = BotDisenchant::FindCandidate(botAI, bot);
    if (!item)
        return false;

    bool const started = botAI->CastSpell(DisenchantPolicy::SPELL, bot, item);
    BotDisenchant::NoteCast(bot, started);
    return started;
}
