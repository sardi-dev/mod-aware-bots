/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "PatrolPullHold.h"

#include "AiObjectContext.h"
#include "BotGuid.h"
#include "Creature.h"
#include "Log.h"
#include "MarkTriggers.h"
#include "MotionMaster.h"
#include "PatrolPullPolicy.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"

#include <algorithm>

namespace
{
// One look at the creatures a second: the closing speed needs two readings apart, and a patrol moves 2 to 7 yd in that time.
constexpr uint32 SCAN_GAP_MS = 1000;
// An earlier reading older than this is no reading (the creature left the list and came back).
constexpr uint32 READING_MAX_AGE_MS = 5000;
constexpr float MS_PER_SECOND = 1000.0f;
}  // namespace

void PatrolPullHold::Scan(PlayerbotAI* botAI, Unit* target, uint32 nowMs)
{
    Player* tank = botAI->GetBot();
    threat = false;
    float bestDistance = 0.0f;
    std::unordered_map<uint64, Seen> next;

    GuidVector const targets = botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get();
    for (BotGuid const& guid : targets)
    {
        Unit* unit = botAI->GetUnit(guid);
        Creature* creature = unit ? unit->ToCreature() : nullptr;
        if (!creature || creature == target || !creature->IsAlive() || creature->IsInCombat() ||
            creature->IsInEvadeMode() || creature->IsPet() || creature->IsTotem() || creature->IsCharmed() ||
            !tank->IsHostileTo(creature))
            continue;

        // A waypoint patrol counts even while it waits at a point; anything else only while it moves, so an idle member
        // of a pack does not.
        bool const boss = MarkedTargetReadyTrigger::IsBossMark(creature);
        MovementGeneratorType const movement = creature->GetMotionMaster()->GetCurrentMovementGeneratorType();
        bool const onPath = movement == WAYPOINT_MOTION_TYPE || creature->isMoving() ||
            (boss && movement == RANDOM_MOTION_TYPE);
        if (!onPath)
            continue;

        float const distanceToMark = creature->GetDistance(target);
        if (PatrolPullPolicy::PackMember(distanceToMark, boss))
            continue;

        // The nearer of the pull spot and the tank's stand: the creature may come to either.
        float const distance = std::min(distanceToMark, tank->GetDistance(creature));
        float previous = PatrolPullPolicy::NO_READING;
        float seconds = 0.0f;
        auto const earlier = seen.find(uint64(creature->GetGUID()));
        if (earlier != seen.end() && getMSTimeDiff(earlier->second.atMs, nowMs) <= READING_MAX_AGE_MS)
        {
            previous = earlier->second.distance;
            seconds = float(getMSTimeDiff(earlier->second.atMs, nowMs)) / MS_PER_SECOND;
        }
        next[uint64(creature->GetGUID())] = { distance, nowMs };

        float const aggro = creature->GetAttackDistance(tank);
        PatrolPullPolicy::Patrol const patrol{ distance, previous, seconds, aggro, boss, true };
        if (!PatrolPullPolicy::Threatens(patrol) || (threat && distance >= bestDistance))
            continue;
        threat = true;
        bestDistance = distance;
        patrolName = creature->GetName();
        patrolEntry = creature->GetEntry();
        patrolBoss = boss;
        patrolDistance = distance;
        patrolClosing = PatrolPullPolicy::ClosingSpeed(distance, previous, seconds);
        patrolAggro = aggro;
    }
    seen.swap(next);
}

bool PatrolPullHold::Holds(PlayerbotAI* botAI, Unit* target)
{
    Player* tank = botAI->GetBot();
    if (uint64(target->GetGUID()) != markGuid)
    {
        Release(tank, "the mark changed");
        seen.clear();
        scanned = false;
        threat = false;
        capSpent = false;
        firstHoldAt = 0;
        markGuid = uint64(target->GetGUID());
    }
    markEntry = target->GetEntry();
    if (capSpent)
        return false;

    uint32 const nowMs = getMSTime();
    if (!scanned || getMSTimeDiff(lastScanMs, nowMs) >= SCAN_GAP_MS)
    {
        Scan(botAI, target, nowMs);
        scanned = true;
        lastScanMs = nowMs;
    }

    if (!threat)
    {
        Release(tank, "the patrol is clear");
        return false;
    }

    time_t const now = time(nullptr);
    if (!holding)
    {
        holding = true;
        holdSince = now;
        // The cap counts from the first hold of this mark: a patrol that steps in and out of the zone must not restart it.
        if (!firstHoldAt)
            firstHoldAt = now;
        SF_LOG_INFO("playerbots", "[PULL] bot=%s target_entry=%u action=patrol hold result=holding patrol=%s "
                    "patrol_entry=%u boss=%u distance=%.1f closing=%.1f aggro=%.1f", tank->GetName().c_str(), markEntry,
                    patrolName.c_str(), patrolEntry, uint32(patrolBoss), patrolDistance, patrolClosing, patrolAggro);
    }
    if (!PatrolPullPolicy::Hold(true, unsigned(now - firstHoldAt)))
    {
        capSpent = true;
        Release(tank, "the cap passed, pulling anyway");
        return false;
    }
    return true;
}

void PatrolPullHold::Release(Player* tank, char const* reason)
{
    if (!holding)
        return;
    holding = false;
    SF_LOG_INFO("playerbots", "[PULL] bot=%s target_entry=%u action=patrol hold result=released reason=%s held=%lds",
                tank->GetName().c_str(), markEntry, reason, long(time(nullptr) - holdSince));
}
