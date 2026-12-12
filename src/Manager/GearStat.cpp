/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "GearStat.h"

#include "GearGap.h"
#include "GearStatCounters.h"
#include "GearStatPolicy.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"

#include <string>
#include <vector>

namespace
{
    // World thread only.
    uint32 sSinceLastMs = 0;
    std::vector<uint64> sLastEvents;

    using GearStatPolicy::Field;

    // The counters in the order of the line. Each is explained in GearStatCounters.h.
    std::vector<Field> Events()
    {
        GearStat::Counters const& c = GearStat::Totals();
        auto load = [](std::atomic<uint64_t> const& counter) { return counter.load(std::memory_order_relaxed); };
        return {
            { "handInGearPicks", load(c.handInGearRewardPicks) },
            { "flightWaitCappedPicks", load(c.flightWaitCappedPicks) },
            { "staleQuestsDropped", load(c.staleQuestsDropped) },
            { "ahGearHeldBack", load(c.auctionGearHeldBack) },
            { "ahGearListed", load(c.auctionGearListed) },
            { "ahGearBought", load(c.auctionGearBought) },
            { "mailEquipScans", load(c.mailEquipScans) },
            { "emptySlotEquips", load(c.emptySlotEquips) },
            { "errandScans", load(c.gearErrandScans) },
            { "errandNoVendor", load(c.gearErrandNoVendor) },
            { "errandStarted", load(c.gearErrandStarted) },
            { "errandBought", load(c.gearErrandBought) },
            { "errandEmptyHanded", load(c.gearErrandEmptyHanded) },
            { "vendorVisits", load(c.vendorVisits) },
            { "vendorNoUpgrade", load(c.vendorNoUpgrade) },
            { "vendorBuyActions", load(c.vendorBuyActions) },
            { "vendorSpent", load(c.vendorSpent) },
            { "lootPoor", load(c.lootPoor) },
            { "lootNormal", load(c.lootNormal) },
            { "lootUncommonPlus", load(c.lootUncommonPlus) },
            { "lootSkippedBagsFull", load(c.lootSkippedBagsFull) },
            { "handInBlockedBags", load(c.handInBlockedBags) },
            { "equipsDone", load(c.equipsDone) },
            { "equipFailures", load(c.equipFailures) },
            { "bagsBought", load(c.bagsBought) },
            { "bagsReplaced", load(c.bagsReplaced) },
            { "bagSpend", load(c.bagSpend) },
        };
    }

    // What BotShopping::CountUpgradesAt (the check) and BuyAction (the buy) did with the gear items they read.
    std::vector<Field> VendorItems()
    {
        GearStat::Counters const& c = GearStat::Totals();
        auto load = [](std::atomic<uint64_t> const& counter) { return counter.load(std::memory_order_relaxed); };
        return {
            { "checkOffered", load(c.checkOffered) },
            { "checkNotUpgrade", load(c.checkNotUpgrade) },
            { "checkStock", load(c.checkStock) },
            { "checkReputation", load(c.checkReputation) },
            { "checkExtendedCost", load(c.checkExtendedCost) },
            { "checkMoney", load(c.checkMoney) },
            { "checkAffordable", load(c.checkAffordable) },
            { "buyNotUpgrade", load(c.buyNotUpgrade) },
            { "buyWornIsBetter", load(c.buyWornIsBetter) },
            { "buySlotDone", load(c.buySlotDone) },
            { "buyBudget", load(c.buyBudget) },
            { "buyRefused", load(c.buyRefused) },
            { "buyBought", load(c.buyBought) },
        };
    }

    std::vector<Field> AllFields()
    {
        std::vector<Field> fields = Events();
        std::vector<Field> const items = VendorItems();
        fields.insert(fields.end(), items.begin(), items.end());
        return fields;
    }

    void LogSummary(char const* reason)
    {
        GearStatPolicy::BandTotals bands[GearStatPolicy::BAND_COUNT];
        uint32 bots = 0;
        for (auto const& [guid, bot] : sRandomPlayerbotMgr->GetAllBots())
        {
            if (!bot || !bot->IsInWorld() || !sRandomPlayerbotMgr->IsRandomBot(bot))
                continue;

            GearGap::Summary const gear = GearGap::Summarize(bot);
            GearStatPolicy::BotReading reading;
            reading.level = bot->getLevel();
            reading.filledSlots = gear.filled;
            reading.levelGapSum = gear.levelGapSum;
            reading.gapSlots = gear.gapSlots;
            reading.wornItemLevelSum = gear.wornItemLevelSum;
            reading.bagCapacity = gear.bagCapacity;
            reading.bagFreeSlots = gear.bagFreeSlots;
            reading.money = bot->GetMoney();
            for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            {
                uint32 const questId = bot->GetQuestSlotQuestId(slot);
                if (questId && bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE)
                    ++reading.completedQuests;
            }
            GearStatPolicy::Add(bands, reading);
            ++bots;
        }

        SF_LOG_INFO("playerbots", "[GEARSTAT] summary (%s): %u random bots online, %u minutes per line", reason, bots,
                    sPlayerbotAIConfig->gearStatMinutes);
        for (uint32 band = 0; band < GearStatPolicy::BAND_COUNT; ++band)
            if (bands[band].bots)
                SF_LOG_INFO("playerbots", "[GEARSTAT] %s", GearStatPolicy::FormatBand(band, bands[band]).c_str());

        std::vector<Field> const now = AllFields();
        std::string const interval = GearStatPolicy::FormatFields(now, sLastEvents);
        std::string const total = GearStatPolicy::FormatFields(now, {});
        SF_LOG_INFO("playerbots", "[GEARSTAT] events (since the last line): %s", interval.c_str());
        SF_LOG_INFO("playerbots", "[GEARSTAT] events (since start): %s", total.c_str());
        sLastEvents = GearStatPolicy::Values(now);
    }
}

void GearStat::Update(uint32 diff)
{
    if (!sPlayerbotAIConfig->gearStatEnable)
        return;

    sSinceLastMs += diff;
    if (!GearStatPolicy::Due(sSinceLastMs, sPlayerbotAIConfig->gearStatMinutes))
        return;

    sSinceLastMs = 0;
    LogSummary("interval");
}

void GearStat::LogNow(char const* reason)
{
    if (!sPlayerbotAIConfig->gearStatEnable)
        return;

    sSinceLastMs = 0;
    LogSummary(reason);
}
