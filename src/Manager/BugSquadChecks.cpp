/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#include "BugSquadChecks.h"

#include "BugSquad.h"
#include "BugSquadFindingPolicy.h"
#include "Player.h"
#include "Creature.h"
#include "PlayerbotAI.h"
#include "WorldPosition.h"
#include "Config.h"
#include "Map.h"
#include "SpellAuraDefines.h"
#include "QuestRetryPolicy.h"
#include "Timer.h"

#include <chrono>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace
{
    namespace Policy = BugSquadFindingPolicy;
    std::mutex sMutex;
    std::unordered_map<uint32, std::vector<Policy::ReportStamp>> sReports;
    std::unordered_map<uint32, std::unordered_map<uint32, std::vector<Policy::Attempt>>> sAttempts;
    uint64 const REPORT_COOLDOWN_MS = 60u * 60u * 1000u;
    std::size_t const REPORT_CAPACITY = 128;
}

namespace
{
void Report(Player* bot, Policy::Finding const& finding, bool force = false)
{
    if (!finding.failed) return;
    uint64 const now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    {
        std::lock_guard<std::mutex> guard(sMutex);
        if (!Policy::RecordReport(sReports[bot->GetGUIDLow()], bot->GetName(), finding, now,
                                  REPORT_COOLDOWN_MS, REPORT_CAPACITY) && !force)
            return;
    }
    Policy::LogContext context;
    context.bot = bot->GetName();
    context.map = bot->GetMapId();
    context.x = bot->GetPositionX();
    context.y = bot->GetPositionY();
    context.z = bot->GetPositionZ();
    BugSquad::ReportFinding(Policy::FormatLine(context, finding));
}
}

void BugSquadChecks::OnMissingEnder(Player* bot, uint32 questId, uint32 visits)
{
    if (!BugSquad::IsBugSquadBot(bot))
        return;

    Policy::EnderCheck check;
    check.entity = {"quest", questId};
    check.complete = true;
    check.atEnder = true;
    check.evidence = "visits=" + std::to_string(visits);
    Policy::Finding const finding = Policy::CheckEnder(check);
    Report(bot, finding);
}


void BugSquadChecks::OnLogout(Player* bot)
{
    if (!bot)
        return;
    std::lock_guard<std::mutex> guard(sMutex);
    sReports.erase(bot->GetGUIDLow());
    sAttempts.erase(bot->GetGUIDLow());
}

void BugSquadChecks::OnObjective(Player* bot, char const* type, uint32 id, char const* why, uint32 tries,
                                 std::string const& diagnostics, bool stuck)
{
    if (!BugSquad::IsBugSquadBot(bot)) return;
    std::string const evidence = std::string("why=") + why + " tries=" + std::to_string(tries) + diagnostics;
    if (stuck)
    {
        Policy::ReachabilityCheck c;
        c.entity = {type, id}; c.threshold = 1; c.attempts.push_back({Policy::Method::Path, false, why}); c.evidence = evidence;
        Report(bot, Policy::CheckReachability(c));
    }
    else
    {
        Policy::ObjectiveCheck c;
        c.entity = {type, id}; c.actions = tries; c.threshold = 1; c.evidence = evidence;
        Report(bot, Policy::CheckObjective(c));
    }
}

void BugSquadChecks::OnDrop(Player* bot, uint32 item, char const* why, uint32 tries, uint32 held, uint32 needed,
                            std::string const& diagnostics)
{
    if (!BugSquad::IsBugSquadBot(bot)) return;
    Policy::DropCheck c;
    c.entity = {"item", item}; c.questCondition = true; c.kills = tries; c.threshold = 1;
    c.evidence = std::string("why=") + why + " tries=" + std::to_string(tries) + " held=" + std::to_string(held) +
                 " needed=" + std::to_string(needed) + diagnostics;
    Report(bot, Policy::CheckDrop(c));
}

void BugSquadChecks::OnGiver(Player* bot, uint32 entry, WorldObject* object, char const* why, float distance)
{
    if (!BugSquad::IsBugSquadBot(bot)) return;
    Policy::GiverCheck c;
    c.entity = {"creature", entry}; c.inRange = true;
    Creature* creature = object ? object->ToCreature() : nullptr;
    c.loaded = creature != nullptr;
    if (creature)
    {
        c.alive = creature->IsAlive(); c.samePhase = bot->InSamePhase(creature);
        c.questGiver = creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER);
    }
    c.evidence = std::string("why=") + why + " distance=" + std::to_string(distance);
    Report(bot, Policy::CheckGiver(c));
}

bool BugSquadChecks::BeforeAbandon(Player* bot, PlayerbotAI* ai, uint32 questId, char const* reason, WorldPosition const* goal)
{
    if (!BugSquad::IsBugSquadBot(bot)) return true;
    Policy::RetryDecision decision;
    {
        std::lock_guard<std::mutex> guard(sMutex);
        auto& quests = sAttempts[bot->GetGUIDLow()];
        // Core quest changes outside this action are noticed when this bot next needs the ladder.
        for (auto it = quests.begin(); it != quests.end();)
            if (bot->GetQuestStatus(it->first) != QUEST_STATUS_INCOMPLETE) it = quests.erase(it);
            else ++it;
        if (quests.size() >= 64 && !quests.count(questId)) quests.erase(quests.begin());
        auto& attempts = quests[questId];
        decision = Policy::ReserveRetry(attempts, reason);
    }
    if (decision.giveUp)
    {
        Policy::ReachabilityCheck c;
        c.entity = {"quest", questId}; c.threshold = 4;
        { std::lock_guard<std::mutex> guard(sMutex); c.attempts = sAttempts[bot->GetGUIDLow()][questId]; }
        c.evidence = std::string("abandon reason=") + reason;
        Report(bot, Policy::CheckReachability(c), true);
        return true;
    }
    if (decision.next == Policy::Method::MountOff)
        bot->RemoveAurasByType(SPELL_AURA_MOUNTED);
    if (decision.next == Policy::Method::UnseenHop)
    {
        WorldPosition landing = goal ? *goal : WorldPosition();
        bool const allowed = sConfigMgr->GetBoolDefault("AiPlayerbot.BugSquad.UnseenHop", true) && goal &&
            landing != WorldPosition() && landing.GetMapId() == bot->GetMapId() && bot->GetMap() && bot->IsAlive() &&
            !bot->IsInCombat() && !bot->IsInFlight() && !bot->GetTransport() && !bot->GetVehicle() &&
            !bot->IsBeingTeleported() && !ai->HasPlayerNearby(bot->GetMap()->GetVisibilityRange()) &&
            !ai->HasPlayerNearby(&landing, bot->GetMap()->GetVisibilityRange());
        if (!allowed || !bot->TeleportTo(landing))
        {
            { std::lock_guard<std::mutex> guard(sMutex); sAttempts[bot->GetGUIDLow()][questId].back().error = "hop unavailable or failed"; }
            return BeforeAbandon(bot, ai, questId, reason, goal);
        }
    }
    // Release the ordinary retry hold so the selected quest can run again.
    QuestRetryPolicy::Failure& failure = ai->GetQuestRetries()[questId];
    failure.at = getMSTime() - QuestRetryPolicy::Delay(failure);
    return false;
}

void BugSquadChecks::OnQuestFinished(Player* bot, uint32 questId)
{
    // Every bot finishes quests; only the squad has attempts to forget, so the others skip the lock
    if (!BugSquad::IsBugSquadBot(bot))
        return;
    std::lock_guard<std::mutex> guard(sMutex);
    auto it = sAttempts.find(bot->GetGUIDLow());
    if (it != sAttempts.end()) it->second.erase(questId);
}
