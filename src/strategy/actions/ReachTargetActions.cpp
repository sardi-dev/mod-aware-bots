/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

#include "ReachTargetActions.h"

#include "AttackersValue.h"
#include "CcDutyTargetValue.h"
#include "CrowdControlMarkPolicy.h"
#include "Creature.h"
#include "PathGenerator.h"
#include "PullSightPolicy.h"
#include "Timer.h"
#include "Event.h"
#include "Group.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ServerFacade.h"
#include "ResurrectPolicy.h"
#include "ReachPolicy.h"

#include "Log.h"

#include <algorithm>

bool ReachTargetAction::Execute(Event event)
{
    return ReachCombatTo(AI_VALUE(Unit*, GetTargetName()), distance);
}

bool ReachTargetAction::isUseful()
{
    // do not move while staying (AC ReachTargetActions.cpp, #827)
    if (botAI->HasStrategy("stay", botAI->GetState()))
    {
        return false;
    }

    // do not move while casting
    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr)
    {
        return false;
    }
    Unit* target = GetTarget();
    if (!target)
        return false;
    // float dis = distance + CONTACT_DISTANCE;
    // sServerFacade->IsDistanceGreaterThan(AI_VALUE2(float, "distance", GetTargetName()), distance);
    if (!bot->IsWithinCombatRange(target, distance))
        return true;

    // BT-187: in range of the stale combat target but out of its sight (a watcher on the floor below the ledge): walk
    // on until the bot sees it. Only that target, so no sight test runs for the usual in-range target.
    return AttackersValue::KeepsStaleTargetWithoutSight(botAI, target) && !bot->IsWithinLOSInMap(target);
}

std::string const ReachTargetAction::GetTargetName() { return "current target"; }

CastReachTargetSpellAction::CastReachTargetSpellAction(PlayerbotAI* botAI, std::string const spell, float distance)
    : CastSpellAction(botAI, spell), distance(distance)
{
}
bool CastReachTargetSpellAction::isUseful()
{
    // do not move while staying (AC ReachTargetActions.cpp, #827)
    if (botAI->HasStrategy("stay", botAI->GetState()))
    {
        return false;
    }

    Unit* target = GetTarget();
    if (!target)
        return false;

    float const dist = AI_VALUE2(float, "distance", "current target");
    if (!sServerFacade->IsDistanceGreaterThan(dist, (distance + sPlayerbotAIConfig->contactDistance)))
        return false;

    // issue #98: there was no upper bound here, and PlayerbotAI::CanCastSpell deliberately lets
    // SPELL_FAILED_OUT_OF_RANGE through (for casts broken by movement). So a bot whose target was
    // out of a gap-closer's range kept re-picking it every tick and never reached melee - measured
    // 35 charge attempts and 35 heroic-leap attempts for one bot in five minutes, with no effect.
    // Bound it by the spell's own maximum range.
    uint32 const spellId = AI_VALUE2(uint32, "spell id", spell);
    SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!spellInfo)
        return false;

    float const maxRange = spellInfo->GetMaxRange(false, bot);
    return !(maxRange > 0.0f && dist > maxRange);
}

ReachSpellAction::ReachSpellAction(PlayerbotAI* botAI)
    : ReachTargetAction(botAI, "reach spell", botAI->GetRange("spell"))
{
}

namespace
{
// The controller has no sight of its mark and stands at the aggro standoff: a walk closer would end in contact (BT-840).
bool AtStandoffWithoutSight(Player* bot, Unit* target)
{
    return !bot->IsWithinLOSInMap(target) &&
           !CrowdControlMarkPolicy::CanStepCloser(CcDuty::ApproachDistance(bot, target), bot->GetDistance(target), false,
                                                  CcDuty::Standoff(bot, target));
}
}  // namespace

bool ReachCcDutyTargetAction::Execute(Event event)
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    distance = CcDuty::ReachDistance(bot, target);
    bool const atStandoff = AtStandoffWithoutSight(bot, target);
    bool moved = false;
    if (atStandoff)
    {
        // The walk closer would end in contact with the pack: look for another angle instead, once in a while.
        botAI->ccMarkState.sightSearchedAtMs = getMSTime() ? getMSTime() : 1;
        moved = WalkToSightSpot(target);
    }
    else
        moved = ReachTargetAction::Execute(event);
    // BT-811: why a controller did not walk before the pull; one line per few seconds.
    uint32 const now = getMSTime();
    if (!lastLogMs || now - lastLogMs >= CcDuty::DutyDiagMs)
    {
        lastLogMs = now ? now : 1;
        SF_LOG_INFO("playerbots", "[CC] %s reach %s want=%.1f now=%.1f los=%d moved=%d why=%s", bot->GetName().c_str(),
                    target->GetName().c_str(), distance, bot->GetDistance(target), bot->IsWithinLOSInMap(target) ? 1 : 0,
                    moved ? 1 : 0, atStandoff ? (moved ? "sight spot" : "no sight spot") : ReachFailure());
    }
    return moved;
}

bool ReachCcDutyTargetAction::WalkToSightSpot(Unit* target)
{
    constexpr float EYE_HEIGHT = 1.5f;
    float const standoff = CcDuty::Standoff(bot, target);
    CrowdControlMarkPolicy::SightRings const rings = CrowdControlMarkPolicy::RingsFor(standoff, CcDuty::ApproachDistance(bot, target));
    if (!rings.count)
        return false;

    // Creatures that would join: a spot or a path point inside their aggro radius wakes them.
    std::vector<std::pair<Unit*, float>> sleepers;
    GuidVector const targets = context->GetValue<GuidVector>("possible targets no los")->Get();
    for (BotGuid const& guid : targets)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && unit != target && unit->IsAlive() && !unit->IsInCombat() && bot->IsHostileTo(unit))
            sleepers.emplace_back(unit, unit->ToCreature() ? unit->ToCreature()->GetAttackDistance(bot) : 0.0f);
    }
    auto const wakes = [&](float x, float y, float z)
    {
        for (auto const& sleeper : sleepers)
            if (sleeper.first->GetExactDist(x, y, z) < sleeper.second + CrowdControlMarkPolicy::AGGRO_MARGIN_YARDS - 2.0f)
                return true;
        return false;
    };

    struct Spot { float distance, x, y, z; };
    std::vector<Spot> spots;
    float const targetX = target->GetPositionX(), targetY = target->GetPositionY(), targetZ = target->GetPositionZ();
    for (unsigned r = 0; r < rings.count; ++r)
        for (unsigned i = 0; i < PullSightPolicy::SPOTS_PER_RING; ++i)
        {
            float dx, dy;
            PullSightPolicy::RingOffset(rings.yards[r], i, dx, dy);
            float const x = targetX + dx, y = targetY + dy;
            float const z = bot->GetMap()->GetHeight(x, y, targetZ + PullSightPolicy::MAX_SPOT_DZ);
            if (z <= INVALID_HEIGHT || !PullSightPolicy::SameFloor(z, targetZ) || !PullSightPolicy::SameFloor(z, bot->GetPositionZ()) ||
                !target->IsWithinLOS(x, y, z + EYE_HEIGHT) || wakes(x, y, z))
                continue;
            spots.push_back({ bot->GetExactDist(x, y, z), x, y, z });
        }
    std::sort(spots.begin(), spots.end(), [](Spot const& a, Spot const& b) { return a.distance < b.distance; });

    unsigned searches = 0;
    for (Spot const& spot : spots)
    {
        if (searches++ >= PullSightPolicy::PATH_SEARCHES)
            break;
        PathGenerator path(bot);
        path.CalculatePath(spot.x, spot.y, spot.z, false);
        uint32 const type = uint32(path.GetPathType());
        if (!(type & PATHFIND_NORMAL) || (type & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORT)))
            continue;
        Movement::PointsArray const& points = path.GetPath();
        float length = 0.0f;
        bool safe = true;
        for (size_t p = 0; p < points.size(); ++p)
        {
            if (p)
                length += (points[p] - points[p - 1]).length();
            if (wakes(points[p].x, points[p].y, points[p].z) ||
                target->GetExactDist(points[p].x, points[p].y, points[p].z) < standoff - CrowdControlMarkPolicy::AGGRO_MARGIN_YARDS)
                safe = false;
        }
        if (!safe || !PullSightPolicy::PathIsShort(length, spot.distance))
            continue;
        if (MoveTo(target->GetMapId(), spot.x, spot.y, spot.z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true))
            return true;
    }
    return false;
}

bool ReachCcDutyTargetAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target || !CcDuty::NeedsApproach(botAI))
        return false;

    distance = CcDuty::ReachDistance(bot, target);
    // At the standoff without sight the reach distance is already met; the sight spot search is what is left to do.
    if (AtStandoffWithoutSight(bot, target))
        return !botAI->HasStrategy("stay", botAI->GetState()) && !bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    return ReachTargetAction::isUseful();
}

ReachPartyMemberToHealAction::ReachPartyMemberToHealAction(PlayerbotAI* botAI)
    : ReachTargetAction(botAI, "reach party member to heal", botAI->GetRange("heal"))
{
}

std::string const ReachPartyMemberToHealAction::GetTargetName() { return "party member to heal"; }

Unit* ReachPartyMemberToHealAction::FindHurtMemberOutOfSight(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    GuidVector focusTargets;
    if (botAI->HasStrategy("focus heal targets", BOT_STATE_COMBAT))
        focusTargets = botAI->GetAiObjectContext()->GetValue<GuidVector>("focus heal targets")->Get();

    Player* worst = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !member->IsInWorld() || member->FindMap() != bot->FindMap())
            continue;

        if (!focusTargets.empty() && std::find(focusTargets.begin(), focusTargets.end(), member->GetGUID()) == focusTargets.end())
            continue;

        if (member->GetHealthPct() >= sPlayerbotAIConfig->mediumHealth ||
            bot->GetDistance2d(member) > sPlayerbotAIConfig->sightDistance)
            continue;

        // In sight and in range: "party member to heal" handles this member.
        if (bot->IsWithinLOSInMap(member) && bot->GetDistance2d(member) < sPlayerbotAIConfig->healDistance * 2)
            continue;

        if (!worst || member->GetHealthPct() < worst->GetHealthPct())
            worst = member;
    }
    return worst;
}

Unit* ReachPartyMemberToHealAction::SelectHealReachTarget(PlayerbotAI* botAI, Unit* visible)
{
    // BT-117: a critical member behind a wall goes before a visible member who is not critical. A critical visible
    // member needs no search (the search traces a line of sight per hurt member).
    if (visible && visible->GetHealthPct() <= sPlayerbotAIConfig->criticalHealth)
        return visible;

    Unit* hidden = FindHurtMemberOutOfSight(botAI);
    if (hidden && (!visible || hidden->GetHealthPct() < sPlayerbotAIConfig->criticalHealth))
        return hidden;

    return visible;
}

bool ReachPartyMemberToHealAction::Execute(Event event)
{
    Unit* visible = AI_VALUE(Unit*, GetTargetName());
    Unit* target = SelectHealReachTarget(botAI, visible);
    if (target == visible)
        return target && ReachTargetAction::Execute(event);

    // BT-155: path toward hidden members; MoveNear rejects destinations outside current sight.
    return target && MoveTo(target, ReachPolicy::HiddenApproachDistance());
}

bool ReachPartyMemberToHealAction::isUseful()
{
    Unit* visible = AI_VALUE(Unit*, GetTargetName());
    Unit* target = SelectHealReachTarget(botAI, visible);
    if (target == visible)
        return target && ReachTargetAction::isUseful();

    if (botAI->HasStrategy("stay", botAI->GetState()) || bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr)
        return false;

    return target != nullptr;
}

ReachPartyMemberToResurrectAction::ReachPartyMemberToResurrectAction(PlayerbotAI* botAI)
    : ReachTargetAction(botAI, "reach party member to resurrect", botAI->GetRange("spell"))
{
}

std::string const ReachPartyMemberToResurrectAction::GetTargetName() { return "party member to resurrect"; }

namespace
{
// The bot is close enough, and does not walk, when it sees the body within this distance.
constexpr float RESURRECT_CLOSE_ENOUGH_DISTANCE = 20.0f;
}  // namespace

WorldObject* ReachPartyMemberToResurrectAction::ResurrectionGoal(Unit* dead) const
{
    Player* player = dead->ToPlayer();
    Corpse* corpse = player ? player->GetCorpse() : nullptr;
    return corpse && corpse->GetMapId() == bot->GetMapId() ? static_cast<WorldObject*>(corpse) : dead;
}

bool ReachPartyMemberToResurrectAction::Execute(Event event)
{
    if (bot->IsInCombat())
        return ReachTargetAction::Execute(event);

    Unit* dead = AI_VALUE(Unit*, GetTargetName());
    if (!dead)
        return false;

    WorldObject* goal = ResurrectionGoal(dead);
    return MoveTo(goal, ResurrectPolicy::ApproachDistance(bot->IsWithinLOSInMap(goal)));
}

bool ReachPartyMemberToResurrectAction::isUseful()
{
    if (bot->IsInCombat())
        return ReachTargetAction::isUseful();

    if (botAI->HasStrategy("stay", botAI->GetState()) || bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr)
        return false;

    Unit* dead = AI_VALUE(Unit*, GetTargetName());
    if (!dead)
        return false;

    WorldObject* goal = ResurrectionGoal(dead);
    return bot->GetDistance(goal) > RESURRECT_CLOSE_ENOUGH_DISTANCE || !bot->IsWithinLOSInMap(goal);
}
