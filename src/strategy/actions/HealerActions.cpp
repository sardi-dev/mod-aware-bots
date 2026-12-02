/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "HealerActions.h"

#include "DungeonHazards.h"
#include "HealerGuardrails.h"
#include "HealerSightPolicy.h"
#include "MarkTriggers.h"
#include "PlayerbotSpec.h"
#include "MarkPullPolicy.h"
#include "ReachPolicy.h"
#include "Log.h"
#include <algorithm>
#include <cstdio>
#include <ctime>

#include "Event.h"
#include "MovePathMath.h"
#include "PathGenerator.h"
#include "Timer.h"
#include "Playerbots.h"

namespace
{
// How close the healer walks to a tank it cannot see, in yards: near enough to have line of sight around a corner.
constexpr float TANK_OUT_OF_SIGHT_APPROACH_DISTANCE = 8.0f;
// How close it walks to a tank it sees but stands too far from: a few yards inside its heal range, never into melee.
constexpr float TANK_IN_SIGHT_RANGE_MARGIN = 8.0f;

// The main tank of the group on the healer's map, found by the group and not by the "main tank" value: that one drops a tank
// out of the healer's sight, which is the case the spot search is for, and it is cached on a raw pointer.
Player* FindGroupMainTank(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->IsInWorld() && member->GetMap() == bot->GetMap() &&
            PlayerBotSpec::IsMainTank(member))
            return member;
    }
    return nullptr;
}
}  // namespace

bool HealerReachTankAction::Execute(Event /*event*/)
{
    Unit* tank = AI_VALUE(Unit*, "healer tank to reach");
    if (!tank)
        return false;

    // BT-883: while the step into sight owns the walks (a member is picked, or it gave up a moment ago) and a dungeon hazard
    // is live, this walk, which does not know the shapes, waits.
    if ((botAI->healerSight.pickedGuid || HealerSightPolicy::GivenUp(botAI->healerSight.giveUpAtMs, getMSTime())) &&
        DungeonHazards(bot).Any())
        return false;

    bool const inSight = bot->IsWithinLOSInMap(tank);
    float const healReach =
        std::max(sPlayerbotAIConfig->healDistance - TANK_IN_SIGHT_RANGE_MARGIN, TANK_OUT_OF_SIGHT_APPROACH_DISTANCE);
    // In a fight the walk to a tank out of sight ends at the first point of the route where the healer sees him within
    // heal reach, not 8 yd from him: that walk took her round the corner into the pack the tank holds.
    if (ReachPolicy::UseHealingPath(inSight, bot->IsInCombat(), tank->IsInCombat()))
    {
        PathGenerator path(bot);
        path.CalculatePath(tank->GetPositionX(), tank->GetPositionY(), tank->GetPositionZ(), false);
        if (path.GetPathType() & (PATHFIND_NORMAL | PATHFIND_INCOMPLETE))
        {
            Movement::PointsArray const& points = path.GetPath();
            std::size_t const stop = MovePathMath::FirstPointWhere(points, [&](G3D::Vector3 const& p)
            {
                return tank->GetExactDist(p.x, p.y, p.z) <= healReach && tank->IsWithinLOS(p.x, p.y, p.z);
            });
            if (stop < points.size())
                return MoveTo(bot->GetMapId(), points[stop].x, points[stop].y, points[stop].z, false, false, false,
                              false, MovementPriority::MOVEMENT_COMBAT);
        }
    }
    return MoveTo(tank, inSight ? healReach : ReachPolicy::HiddenApproachDistance());
}

bool HealerReachTankAction::isUseful()
{
    if (botAI->HasStrategy("stay", botAI->GetState()) || bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr)
        return false;

    return AI_VALUE(Unit*, "healer tank to reach") != nullptr;
}

Value<Unit*>* CastHealerProactiveHotAction::GetTargetValue()
{
    return context->GetValue<Unit*>("healer proactive target");
}

bool MarkHealerMoveIntoSightAction::Execute(Event /*event*/)
{
    Unit* mark = nullptr;
    Player* tank = MarkHealerOutOfSightTrigger::BlockingTank(botAI, &mark);
    auto& state = botAI->markHealerSight;
    long const now = long(time(nullptr));
    if (!tank || !mark || state.tankGuid != tank->GetGUID() || state.markGuid != mark->GetGUID() ||
        !MarkPullPolicy::HealerWalksIntoSight(state.blockedSince, now, bot->GetDistance(tank), bot->IsWithinLOSInMap(tank)))
        return false;
    if (!state.walkSince)
    {
        state.walkSince = now;
        SF_LOG_INFO("playerbots", "[MARKPULL] %s moves into sight of %s at %.1f yd (mark %u)",
                    bot->GetName().c_str(), tank->GetName().c_str(), bot->GetDistance(tank), mark->GetEntry());
    }
    // The tank's own position is in its sight; MoveTo follows the navmesh around the obstacle.
    return MoveTo(tank->GetMapId(), tank->GetPositionX(), tank->GetPositionY(), tank->GetPositionZ(), false, false,
                  false, false, MovementPriority::MOVEMENT_COMBAT);
}

bool HealerStepIntoSightAction::isUseful()
{
    if (botAI->HasStrategy("stay", botAI->GetState()) || bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr)
        return false;

    // The value is only asked whether it names someone; the member is found again by guid (SightMember).
    return AI_VALUE(Unit*, "healer sight member") != nullptr && SightMember() != nullptr;
}

Player* HealerStepIntoSightAction::SightMember()
{
    uint64 const guid = botAI->healerSight.pickedGuid;
    if (!guid)
        return nullptr;
    // The value is cached for a second: the member may have logged out or changed map since, and a test of sight on
    // another map's collision tree runs against that map's own thread.
    Player* member = ObjectAccessor::GetPlayer(*bot, ObjectGuid(guid));
    return member && member->IsInWorld() && member->IsAlive() && member->GetMap() == bot->GetMap() ? member : nullptr;
}

bool HealerStepIntoSightAction::Execute(Event /*event*/)
{
    Unit* member = SightMember();
    if (!member)
        return false;

    HealerSightPolicy::State& state = botAI->healerSight;
    uint32 const clock = getMSTime();
    uint32 const now = clock ? clock : 1;

    // The value is read once a second: look again before walking, a member may have moved into sight meanwhile.
    bool const inSight = bot->IsWithinLOSInMap(member);
    bool const inRange = bot->GetDistance2d(member) <= sPlayerbotAIConfig->healDistance;
    if (inSight && inRange)
    {
        state.Seen();
        return false;
    }

    // A walk launched a moment ago is left to finish: a new search would turn the healer round on every tick.
    if (state.memberId == uint64(member->GetGUID()) &&
        HealerSightPolicy::WalkInFlight(state.walkStartedMs, now, bot->isMoving()))
        return true;
    if (!HealerSightPolicy::MaySearch(state.lastSearchMs, now))
        return false;
    state.lastSearchMs = now;

    if (!state.NoteStep(uint64(member->GetGUID())))
    {
        GiveUp(member, "five steps and still no sight of him", now);
        return false;
    }

    Unit* tank = FindGroupMainTank(bot);
    DungeonHazards const hazards(bot);
    char const* why = "no spot with sight of him";
    if (WalkToSpot(member, tank, hazards, now, why))
        return true;

    // No spot (the member stands where nothing round him sees him): the BT-155 walk to him, by path with the BT-858
    // fallback. Not when a hazard is live: that walk does not know the shapes.
    if (!hazards.Any())
    {
        float const healReach =
            std::max(sPlayerbotAIConfig->healDistance - TANK_IN_SIGHT_RANGE_MARGIN, TANK_OUT_OF_SIGHT_APPROACH_DISTANCE);
        float const distance = bot->GetDistance(member);
        if (ReachCombatTo(member, healReach))
        {
            state.walkStartedMs = now;
            char how[160];
            std::snprintf(how, sizeof(how), "%s, so by path to him", why);
            Announce(member, inSight ? "out of heal range" : "no line of sight", how, distance, 0.0f, now);
            return true;
        }
        why = ReachFailure();
    }
    GiveUp(member, why, now);
    return false;
}

bool HealerStepIntoSightAction::WalkToSpot(Unit* member, Unit* tank, DungeonHazards const& hazards, uint32 now,
                                           char const*& why)
{
    // IsWithinLOS lifts both ends by the height of a standing player itself, so the spot's ground z is passed as it is.
    Map* map = bot->GetMap();
    if (!map)
        return false;

    using namespace HealerSightPolicy;
    Spot spots[SPOT_COUNT];
    std::size_t count = 0;
    float const memberZ = member->GetPositionZ();
    for (unsigned ring = 0; ring < RINGS; ++ring)
        for (unsigned i = 0; i < PullSightPolicy::SPOTS_PER_RING; ++i)
        {
            float dx = 0.0f, dy = 0.0f;
            PullSightPolicy::RingOffset(RingYards(sPlayerbotAIConfig->healDistance, ring), i, dx, dy);
            float const x = member->GetPositionX() + dx;
            float const y = member->GetPositionY() + dy;
            // The ground search starts as high above the member as a spot may lie, so a ledge over him is found.
            float const z = map->GetHeight(x, y, memberZ + SPOT_MAX_DZ);
            if (z <= INVALID_HEIGHT || !SpotFloorOk(z, memberZ) || !member->IsWithinLOS(x, y, z))
                continue;
            Spot& spot = spots[count++];
            spot.x = x;
            spot.y = y;
            spot.z = z;
            spot.fromBot = bot->GetExactDist(x, y, z);
            spot.seesMember = true;
            spot.seesTank = !tank || tank == member || tank->IsWithinLOS(x, y, z);
            spot.inHazard = hazards.Blocks(x, y, HAZARD_MARGIN_YARDS);
        }

    std::size_t order[SPOT_COUNT];
    std::size_t const usable = Order(spots, count, order);
    if (!usable)
    {
        why = count ? "every spot with sight of him is inside a hazard" : "no spot with sight of him";
        return false;
    }

    why = "no complete path to a spot with sight of him";
    bool const inSight = bot->IsWithinLOSInMap(member);
    for (std::size_t n = 0; n < usable && n < PATH_SEARCHES; ++n)
    {
        Spot const& spot = spots[order[n]];
        PathGenerator path(bot);
        path.CalculatePath(spot.x, spot.y, spot.z, false);
        uint32 const type = uint32(path.GetPathType());
        bool const complete = (type & PATHFIND_NORMAL) && !(type & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORT));
        Movement::PointsArray const& points = path.GetPath();
        float length = 0.0f;
        bool crossesHazard = false;
        for (std::size_t p = 0; complete && p < points.size(); ++p)
        {
            if (p)
                length += (points[p] - points[p - 1]).length();
            if (hazards.Any() && hazards.Blocks(points[p].x, points[p].y, 0.0f))
                crossesHazard = true;
        }
        if (crossesHazard)
        {
            why = "the way to a spot with sight of him crosses a hazard";
            continue;
        }
        if (!PathAcceptable(complete, length, spot.fromBot))
            continue;

        if (MoveTo(member->GetMapId(), spot.x, spot.y, spot.z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT,
                   true))
        {
            botAI->healerSight.walkStartedMs = now;
            Announce(member, inSight ? "out of heal range" : "no line of sight",
                     spot.seesTank ? "to a spot that sees him and the tank" : "to a spot that sees him", length,
                     member->GetExactDist(spot.x, spot.y, spot.z), now);
            return true;
        }
        why = MoveRefusal()[0] ? MoveRefusal() : "the walk was refused";
    }
    return false;
}

void HealerStepIntoSightAction::Announce(Unit* member, char const* reason, char const* how, float walk,
                                         float spotFromMember, uint32 now)
{
    HealerSightPolicy::State& state = botAI->healerSight;
    if (!HealerSightPolicy::LogDue(state.lastLogMs, now))
        return;
    state.lastLogMs = now;
    SF_LOG_INFO("playerbots", "[HEAL] %s steps into sight of %s at %u percent (%s, %.1f yd away): %s, walks %.1f yd, "
                "%.1f yd from him", bot->GetName().c_str(), member->GetName().c_str(), unsigned(member->GetHealthPct()),
                reason, bot->GetDistance(member), how, walk, spotFromMember);
}

void HealerStepIntoSightAction::GiveUp(Unit* member, char const* why, uint32 now)
{
    botAI->healerSight.GiveUp(now);
    SF_LOG_INFO("playerbots", "[HEAL] %s gives up stepping into sight of %s at %u percent for %u s: %s (%.1f yd away)",
                bot->GetName().c_str(), member->GetName().c_str(), unsigned(member->GetHealthPct()),
                HealerSightPolicy::GIVE_UP_MS / 1000u, why, bot->GetDistance(member));
}
