/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GEAR_STAT_COUNTERS_H
#define AWARE_BOTS_GEAR_STAT_COUNTERS_H

#include <atomic>
#include <cstdint>

// Event counters of the gear sources (hand-in order, auction house, vendor buying, gear errand). Bots update on two map
// threads, so every counter is an atomic bumped with relaxed ordering; the [GEARSTAT] summary (Manager/GearStat.cpp) reads
// them on the world thread and prints the change since its last line.
namespace GearStat
{
struct Counters
{
    // Quest hand-in (QuestBacklogPolicy.h). A "pick" is one idle decision of one bot, so a bot that waits for a flight path
    // counts once per pick, not once per quest.
    std::atomic<uint64_t> handInGearRewardPicks{0};   // the picked hand-in trip pays a gear reward the bot can use
    std::atomic<uint64_t> flightWaitCappedPicks{0};   // a far hand-in no longer waits for a flight path (cap reached)
    std::atomic<uint64_t> staleQuestsDropped{0};      // completed quests with a far ender dropped after the days limit

    // Auction house (GearAuctionPolicy.h). Pieces, not passes: a piece counts once when it is first held back.
    std::atomic<uint64_t> auctionGearHeldBack{0};     // gear pieces kept from the vendor for the auction house
    std::atomic<uint64_t> auctionGearListed{0};       // armor or weapon listings the bots put on the house
    std::atomic<uint64_t> auctionGearBought{0};       // gear upgrades the bots bought out on the house
    std::atomic<uint64_t> mailEquipScans{0};          // equip scans requested after taking equippable mail items
    std::atomic<uint64_t> emptySlotEquips{0};         // successful equips enabled by the empty-slot rule

    // Gear errand (GearGapPolicy.h, GearErrand.h).
    std::atomic<uint64_t> gearErrandScans{0};         // a town's vendors were read for an upgrade (rate limited per bot)
    std::atomic<uint64_t> gearErrandNoVendor{0};      // a scan found no vendor with an upgrade the bot can pay for
    std::atomic<uint64_t> gearErrandStarted{0};       // the bot picked the gear errand
    std::atomic<uint64_t> gearErrandBought{0};        // the bot spent money on gear at the errand's vendor
    std::atomic<uint64_t> gearErrandEmptyHanded{0};   // the bot reached the vendor and bought nothing

    // Vendor buying, one count per bot visit to a vendor (BotShopping::BuyUpgradesAt: the sell trip, the repair trip and
    // the gear errand call it).
    std::atomic<uint64_t> vendorVisits{0};            // calls
    std::atomic<uint64_t> vendorNoUpgrade{0};         // the check found no upgrade on offer, so the buy action did not run
    std::atomic<uint64_t> vendorBuyActions{0};        // the check found one and the buy action ran
    std::atomic<uint64_t> vendorSpent{0};             // ... and the bot's money went down

    // The check's reading of the gear items (armor and weapons) of the vendors it looked at (BotShopping::CountUpgradesAt
    // when called from BuyUpgradesAt): one count per item, the first reason that applies.
    std::atomic<uint64_t> checkOffered{0};            // gear items read
    std::atomic<uint64_t> checkNotUpgrade{0};         // the usage value says none or worse than what is worn
    std::atomic<uint64_t> checkStock{0};              // the vendor has too few left
    std::atomic<uint64_t> checkReputation{0};         // the bot's standing is too low
    std::atomic<uint64_t> checkExtendedCost{0};       // a currency, item, rating or guild requirement the bot does not meet
    std::atomic<uint64_t> checkMoney{0};              // more than the gear budget
    std::atomic<uint64_t> checkAffordable{0};         // an upgrade the bot can pay for

    // The buy action's reading of the gear items (BuyAction, gear only), one count per item, the first reason that applies.
    // It scans every vendor in interaction range, so it may read items the check did not (another vendor next door).
    std::atomic<uint64_t> buyNotUpgrade{0};           // the usage value says it is no gear need
    std::atomic<uint64_t> buyWornIsBetter{0};         // the piece worn in its slot scores higher
    std::atomic<uint64_t> buySlotDone{0};             // a better piece for the slot was bought a moment ago
    std::atomic<uint64_t> buyBudget{0};               // more than the gear budget
    std::atomic<uint64_t> buyRefused{0};              // the core refused the purchase (stock, reputation, extended cost, bags)
    std::atomic<uint64_t> buyBought{0};               // bought

    // Loot, equips and bag-blocked hand-ins (gear realism measurement, 2026-12-11).
    std::atomic<uint64_t> lootPoor{0};             // grey items stored from a corpse
    std::atomic<uint64_t> lootNormal{0};           // white items stored
    std::atomic<uint64_t> lootUncommonPlus{0};     // green or better items stored
    std::atomic<uint64_t> lootSkippedBagsFull{0};  // max-stack-1 stacks skipped by the near-full-bag rule
    std::atomic<uint64_t> handInBlockedBags{0};    // a reward refused for bag space after the base check passed (per check)
    std::atomic<uint64_t> equipsDone{0};           // a bag item moved into its equipment slot
    std::atomic<uint64_t> equipFailures{0};        // the swap did not move the item into the slot

    // Bags-first buying (WP2, BT-971): purchases on sale and repair trips.
    std::atomic<uint64_t> bagsBought{0};           // bags bought from a vendor
    std::atomic<uint64_t> bagsReplaced{0};         // bought bags that replaced a smaller equipped bag
    std::atomic<uint64_t> bagSpend{0};             // copper spent on bags
};

inline Counters& Totals()
{
    static Counters counters;
    return counters;
}

inline void Bump(std::atomic<uint64_t>& counter)
{
    counter.fetch_add(1, std::memory_order_relaxed);
}
}  // namespace GearStat

#endif
