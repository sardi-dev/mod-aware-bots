/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "DeathGuard.h"

#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"

#include <ctime>
#include <mutex>
#include <unordered_map>

namespace
{
    struct Entry
    {
        DeathGuardPolicy::History history;
        uint32 avoidedZone = 0;
        uint64 avoidUntil = 0;
    };

    // The kill hook and the status update of one bot can run on different map threads (a death on one map, the next
    // update after a teleport on another), so the map is locked.
    std::mutex lock;
    std::unordered_map<uint32, Entry> entries;

    uint64 Now() { return uint64(std::time(nullptr)); }
}

bool DeathGuard::Sick(Player* bot)
{
    return DeathGuardPolicy::SicknessErrands(sPlayerbotAIConfig->deathGuardSicknessErrands,
                                             bot && sRandomPlayerbotMgr->IsRandomBot(bot),
                                             bot && bot->HasAura(DeathGuardPolicy::SICKNESS_SPELL));
}

void DeathGuard::NoteDeath(Player* bot, uint32 questId)
{
    if (!sPlayerbotAIConfig->deathGuardLoopDeaths || !bot || !sRandomPlayerbotMgr->IsRandomBot(bot))
        return;
    std::lock_guard<std::mutex> guard(lock);
    DeathGuardPolicy::Append(entries[bot->GetGUIDLow()].history, {Now(), bot->GetZoneId(), questId});
}

bool DeathGuard::TakeLoop(Player* bot, DeathGuardPolicy::Death& out)
{
    if (!sPlayerbotAIConfig->deathGuardLoopDeaths || !bot)
        return false;
    std::lock_guard<std::mutex> guard(lock);
    auto it = entries.find(bot->GetGUIDLow());
    if (it == entries.end() ||
        !DeathGuardPolicy::FindLoop(it->second.history, Now(), sPlayerbotAIConfig->deathGuardLoopDeaths,
                                    sPlayerbotAIConfig->deathGuardLoopMinutes, out))
        return false;
    it->second.history = DeathGuardPolicy::History{};
    return true;
}

void DeathGuard::Avoid(Player* bot, uint32 zoneId)
{
    if (!sPlayerbotAIConfig->deathGuardAvoidMinutes || !bot || !zoneId)
        return;
    std::lock_guard<std::mutex> guard(lock);
    Entry& entry = entries[bot->GetGUIDLow()];
    entry.avoidedZone = zoneId;
    entry.avoidUntil = Now() + uint64(sPlayerbotAIConfig->deathGuardAvoidMinutes) * 60;
}

bool DeathGuard::Avoided(Player* bot, uint32 zoneId)
{
    if (!bot || !zoneId)
        return false;
    std::lock_guard<std::mutex> guard(lock);
    auto it = entries.find(bot->GetGUIDLow());
    return it != entries.end() && DeathGuardPolicy::Avoided(zoneId, it->second.avoidedZone, it->second.avoidUntil, Now());
}
