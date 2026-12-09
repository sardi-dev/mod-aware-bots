/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "GearErrand.h"
#include "BugSquad.h"

#include "BotShopping.h"
#include "Creature.h"
#include "GearGap.h"
#include "GearGapPolicy.h"
#include "GearStatCounters.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"
#include "Timer.h"

#include <algorithm>
#include <mutex>
#include <unordered_map>

namespace
{
    struct State
    {
        uint32 scannedMs = 0;     // 0 = never
        uint64 vendor = 0;        // the vendor the last scan chose, 0 for none
        uint32 visitedMs = 0;     // 0 = never
    };

    // Bots update on the map threads.
    std::mutex sLock;
    std::unordered_map<uint64, State> sStates;

    bool VisitCooldownOver(State const& state, uint32 now)
    {
        return GearGapPolicy::CooldownOver(state.visitedMs, now, GearGapPolicy::VISIT_COOLDOWN_MS);
    }
}

bool GearErrand::Enabled()
{
    return sPlayerbotAIConfig->gearErrandEnable && BotShopping::RandomBotsEnabled();
}

bool GearErrand::Wanted(Player* bot)
{
    if (!Enabled() || !sRandomPlayerbotMgr->IsRandomBot(bot) || BugSquad::IsBugSquadBot(bot))
        return false;
    {
        std::lock_guard<std::mutex> guard(sLock);
        auto const found = sStates.find(bot->GetGUID());
        if (found != sStates.end() && !VisitCooldownOver(found->second, getMSTime()))
            return false;
    }
    return GearGapPolicy::ErrandWanted(true, bot->getLevel(), GearGap::ErrandGapSlots(bot));
}

Creature* GearErrand::FindVendor(PlayerbotAI* botAI, Player* bot, std::vector<Creature*> const& vendors)
{
    if (vendors.empty() || !Wanted(bot))
        return nullptr;

    uint32 const now = getMSTime();
    {
        std::lock_guard<std::mutex> guard(sLock);
        State const& state = sStates[bot->GetGUID()];
        if (state.scannedMs && !GearGapPolicy::CooldownOver(state.scannedMs, now, GearGapPolicy::SCAN_COOLDOWN_MS))
        {
            // The same answer as the last scan, while its vendor is still among those in reach.
            for (Creature* vendor : vendors)
                if (state.vendor && vendor->GetGUID() == state.vendor)
                    return vendor;
            return nullptr;
        }
    }

    std::vector<Creature*> nearest = vendors;
    std::sort(nearest.begin(), nearest.end(),
              [bot](Creature* a, Creature* b) { return bot->GetExactDist(a) < bot->GetExactDist(b); });
    if (nearest.size() > GearGapPolicy::MAX_VENDORS_PER_SCAN)
        nearest.resize(GearGapPolicy::MAX_VENDORS_PER_SCAN);

    GearStat::Bump(GearStat::Totals().gearErrandScans);
    Creature* chosen = nullptr;
    for (Creature* vendor : nearest)
        if (BotShopping::CountUpgradesAt(botAI, bot, vendor))
        {
            chosen = vendor;
            break;
        }
    if (!chosen)
        GearStat::Bump(GearStat::Totals().gearErrandNoVendor);

    std::lock_guard<std::mutex> guard(sLock);
    State& state = sStates[bot->GetGUID()];
    state.scannedMs = now ? now : 1;
    state.vendor = chosen ? uint64(chosen->GetGUID()) : 0;
    return chosen;
}

void GearErrand::OnStart(Player* bot, Creature* vendor)
{
    {
        // The hourly limit counts from the start, so a trip that never arrives (vendor gone, no path) cannot repeat at once.
        std::lock_guard<std::mutex> guard(sLock);
        uint32 const now = getMSTime();
        sStates[bot->GetGUID()].visitedMs = now ? now : 1;
    }
    GearStat::Bump(GearStat::Totals().gearErrandStarted);
    SF_LOG_INFO("playerbots", "[GEARERRAND] %s level=%u gapSlots=%u goes to vendor %u (%.0f yd)", bot->GetName().c_str(),
                uint32(bot->getLevel()), GearGap::ErrandGapSlots(bot), vendor ? vendor->GetEntry() : 0,
                vendor ? bot->GetExactDist(vendor) : 0.0f);
}

void GearErrand::OnArrival(PlayerbotAI* botAI, Player* bot, Creature* vendor)
{
    {
        std::lock_guard<std::mutex> guard(sLock);
        State& state = sStates[bot->GetGUID()];
        uint32 const now = getMSTime();
        state.visitedMs = now ? now : 1;
        state.vendor = 0;
    }

    bool const bought = vendor && BotShopping::BuyUpgradesAt(botAI, bot, vendor);
    GearStat::Bump(bought ? GearStat::Totals().gearErrandBought : GearStat::Totals().gearErrandEmptyHanded);
    SF_LOG_INFO("playerbots", "[GEARERRAND] %s level=%u at vendor %u: %s, gapSlots now %u", bot->GetName().c_str(),
                uint32(bot->getLevel()), vendor ? vendor->GetEntry() : 0, bought ? "bought gear" : "bought nothing",
                GearGap::ErrandGapSlots(bot));
}
