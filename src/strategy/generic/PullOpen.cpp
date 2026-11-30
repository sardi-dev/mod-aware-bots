/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "PullOpen.h"

#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "PullOpenPolicy.h"

#include <unordered_map>
#include <vector>

namespace
{
struct SeenTarget
{
    uint64 target;
    uint32 since;
    uint32 lastAsked;
};

constexpr size_t MAX_SEEN_PER_BOT = 16;

// Per bot (per map thread): when the bot first asked about each target of the fight in progress.
thread_local std::unordered_map<uint64, std::vector<SeenTarget>> seenByBot;

// Milliseconds since this bot first asked about `target`; a target not asked about for FORGET_MS starts again at 0.
uint32 MsSinceSeen(uint64 botGuid, uint64 target, uint32 now)
{
    std::vector<SeenTarget>& list = seenByBot[botGuid];
    SeenTarget* found = nullptr;
    for (auto it = list.begin(); it != list.end();)
    {
        if (PullOpenPolicy::Forgotten(uint32(now - it->lastAsked)))
        {
            it = list.erase(it);
            continue;
        }
        if (it->target == target)
            found = &*it;
        ++it;
    }
    if (!found)
    {
        if (list.size() >= MAX_SEEN_PER_BOT)
            list.erase(list.begin());
        list.push_back({ target, now, now });
        return 0;
    }
    found->lastAsked = now;
    return uint32(now - found->since);
}

// Five-player dungeon groups only: raids have their own tank rules, battlegrounds and the open world no tank pulls.
Group* DungeonGroup(Player* bot)
{
    Group* group = bot->GetGroup();
    Map* map = bot->GetMap();
    if (!group || group->isRaidGroup() || !map || !map->IsDungeon() || bot->InBattleground())
        return nullptr;
    return group;
}
}  // namespace

bool PullOpen::WaitsForTank(Player* bot, Unit* target)
{
    if (!bot || !target || !target->ToCreature() || !target->IsAlive())
        return false;
    Group* group = DungeonGroup(bot);
    if (!group)
        return false;

    bool hasLiveTank = false;
    bool tankHasThreat = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->FindMap() != bot->FindMap() ||
            !PlayerBotSpec::IsTank(member))
            continue;
        hasLiveTank = true;
        tankHasThreat |= target->GetVictim() == member || target->getThreatManager().getThreat(member) > 0.0f;
    }

    Unit* victim = target->GetVictim();
    Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
    bool const victimIsGroupPlayer = victimPlayer && victimPlayer->GetGroup() == group;
    bool const botIsTank = PlayerBotSpec::IsTank(bot);
    // The clock only runs for a target the wait applies to.
    if (!PullOpenPolicy::WaitApplies(botIsTank, hasLiveTank, tankHasThreat, victimIsGroupPlayer))
        return false;
    return PullOpenPolicy::WaitsForTank(botIsTank, hasLiveTank, tankHasThreat, victimIsGroupPlayer,
        MsSinceSeen(bot->GetGUID(), target->GetGUID(), getMSTime()));
}

bool PullOpen::AreaWakesBystanders(PlayerbotAI* botAI, Unit* target)
{
    Player* bot = botAI->GetBot();
    if (!target || !DungeonGroup(bot))
        return false;

    unsigned unpulled = 0;
    for (BotGuid const guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets")->Get())
    {
        Unit* unit = botAI->GetUnit(guid);
        // The target itself and anything already in a fight is part of this pull; a friend or a critter is no bystander.
        if (!unit || unit == target || !unit->ToCreature() || !unit->IsAlive() || unit->IsInCombat() ||
            !bot->IsValidAttackTarget(unit))
            continue;
        if (unit->GetDistance(target) <= PullOpenPolicy::AOE_BYSTANDER_YARDS ||
            unit->GetDistance(bot) <= PullOpenPolicy::AOE_BYSTANDER_YARDS)
            ++unpulled;
    }
    Unit* victim = target->GetVictim();
    return PullOpenPolicy::AreaWakesBystanders(PlayerBotSpec::IsTank(bot), victim == bot, unpulled);
}
