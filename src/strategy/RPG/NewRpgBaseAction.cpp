/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 *
 * Ported from the mod-playerbots module for AzerothCore (Ai/World/Rpg/Action/NewRpgBaseAction.cpp)
 * into the Legends of Azeroth Pandaria fork.
 */

#include "NewRpgBaseAction.h"
#include "BotCrafting.h"  // BT-811
#include "BotTraining.h"  // BT-811
#include "ProfessionTrainerPolicy.h"  // BT-811
#include "GatherNodeMgr.h"
#include "GearEarnPolicy.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <mutex>  // #843 quest hub search
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "BugSquad.h"
#include "BugSquadChecks.h"
#include "BotScenario.h"
#include "BotAuction.h"
#include "BotEventQuestPolicy.h"
#include "BroadcastHelper.h"
#include "DBCEnums.h"
#include "GossipDef.h"
#include "DBCStores.h"
#include "DBCStructure.h"
#include "GameEventMgr.h"
#include "IVMapManager.h"
#include "ItemUsageValue.h"
#include "ItemVisitors.h"
#include "NewRpgDuelSpot.h"  // #201 (#612): sDuelSpotMgr
#include "NewRpgRoamTransport.h"  // #218 (beyond AC)
#include "QuestGiverDetourPolicy.h"
#include "SpreadCensus.h"  // BT-824: grind and camp picks lean toward grids other players stand in
#include "StaleMovePolicy.h"
#include "TerrainZones.h"  // BT-951
#include "NewRpgSpawnIndex.h"
#include "Map.h"
#include "MoveSpline.h"
#include "MapDefines.h"
#include "PathGenerator.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "OutdoorPvPMgr.h"
#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "MovePathMath.h"
#include "FarHandInPolicy.h"
#include "FarTripFlightPolicy.h"
#include "FarTripBook.h"
#include "GearErrand.h"
#include "GearGap.h"
#include "GearStatCounters.h"
#include "QuestBacklog.h"
#include "QuestBacklogPolicy.h"
#include "TripSpotBook.h"
#include "LoopGuardPolicy.h"
#include "QuestHandInPolicy.h"
#include "QuestPoiHeight.h"  // BT-926
#include "QuestEnderGonePolicy.h"  // BT-931
#include "DeathGuard.h"  // owner decision 2026-12-09
#include "RoamPolicy.h"
#include "PlaystylePolicy.h"
#include "QuestLevelingPolicy.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "SocialLog.h"
#include "RandomPlayerbotMgr.h"
#include "StatsWeightCalculator.h"
#include "Timer.h"
#include "Unit.h"
#include "World.h"
#include "WorldSession.h"

// AC parity (#61 Dalaran finding): AC picks a turn-in giver with CanRewardQuest(quest, 0, false), which on AC
// runs the base checks AND the reward-item bag-space check. On this core the 3-arg overload skips the base
// checks and the 2-arg one skips bag space, so a bot with full bags re-selected the same giver forever
// Both are required here.
static bool CanRewardQuestAC(Player* bot, Quest const* quest)
{
    // AC's third argument is reward-choice index 0; this core takes the choice *item id*, so pass the first
    // choice item (0 matched nothing and skipped the bag check: turn-in livelock).
    uint32 const choiceItem = quest->GetRewChoiceItemsCount() > 0 ? quest->RewardChoiceItemId[0] : 0;
    return bot->CanRewardQuest(quest, false) && bot->CanRewardQuest(quest, choiceItem, false);
}

// BT-152: named holiday sorts cover those omitted by this core's IsSeasonal().
static HolidayIds EventQuestHoliday(Quest const* quest)
{
    switch (-quest->GetZoneOrSort())
    {
        case QUEST_SORT_HALLOWS_END: return HolidayIds::HOLIDAY_HALLOWS_END;
        case QUEST_SORT_DAY_OF_THE_DEAD: return HolidayIds::HOLIDAY_DAY_OF_DEAD;
        case QUEST_SORT_LUNAR_FESTIVAL: return HolidayIds::HOLIDAY_LUNAR_FESTIVAL;
        case QUEST_SORT_MIDSUMMER: return HolidayIds::HOLIDAY_FIRE_FESTIVAL;
        case QUEST_SORT_BREWFEST: return HolidayIds::HOLIDAY_BREWFEST;
        case QUEST_SORT_NOBLEGARDEN: return HolidayIds::HOLIDAY_NOBLEGARDEN;
        case QUEST_SORT_PILGRIMS_BOUNTY: return HolidayIds::HOLIDAY_PILGRIMS_BOUNTY;
        case QUEST_SORT_LOVE_IS_IN_THE_AIR: return HolidayIds::HOLIDAY_LOVE_IS_IN_THE_AIR;
        case QUEST_SORT_CHILDRENS_WEEK: return HolidayIds::HOLIDAY_CHILDRENS_WEEK;
        default: return HolidayIds::HOLIDAY_NONE;
    }
}

static uint16 EventQuestActiveId(Quest const* quest)
{
    uint16 const linked = sGameEventMgr->GetEventIdForQuest(quest);
    if (linked)
        return sGameEventMgr->IsActiveEvent(linked) ? linked : 0;
    HolidayIds const holiday = EventQuestHoliday(quest);
    bool const darkmoon = -quest->GetZoneOrSort() == QUEST_SORT_DARKMOON_FAIRE;
    if (holiday == HolidayIds::HOLIDAY_NONE && !darkmoon)
        return 0;
    auto const& events = sGameEventMgr->GetEventMap();
    for (uint16 id : sGameEventMgr->GetActiveEventList())
        if (id < events.size() && ((holiday != HolidayIds::HOLIDAY_NONE && events[id].holiday_id == holiday) ||
            (darkmoon && (events[id].holiday_id == HolidayIds::HOLIDAY_DARKMOON_FAIRE_ELWYNN ||
                          events[id].holiday_id == HolidayIds::HOLIDAY_DARKMOON_FAIRE_THUNDER ||
                          events[id].holiday_id == HolidayIds::HOLIDAY_DARKMOON_FAIRE_SHATTRATH ||
                          events[id].holiday_id == HolidayIds::HOLIDAY_DARKMOON_FAIRE_TEROKKAR))))
            return id;
    return 0;
}

bool IsEventQuest(Quest const* quest)
{
    int32 const sort = -quest->GetZoneOrSort();
    return sGameEventMgr->GetEventIdForQuest(quest) || EventQuestHoliday(quest) != HolidayIds::HOLIDAY_NONE ||
           sort == QUEST_SORT_SEASONAL || sort == QUEST_SORT_DARKMOON_FAIRE || quest->IsSeasonal();
}

// BT-152: cap diagnostic volume across all bots without retaining per-bot state.
static void LogEventQuest(Player* bot, Quest const* quest, char const* action)
{
    if (!IsEventQuest(quest))
        return;
    uint16 const eventId = EventQuestActiveId(quest);
    static std::mutex lock;
    static uint32 lastLog = 0;
    static bool logged = false;
    constexpr uint32 EVENT_LOG_INTERVAL_MS = 10 * IN_MILLISECONDS;
    std::lock_guard<std::mutex> guard(lock);
    if (logged && GetMSTimeDiffToNow(lastLog) < EVENT_LOG_INTERVAL_MS)
        return;
    logged = true;
    lastLog = getMSTime();
    SF_LOG_INFO("playerbots", "[EVENTQ] bot=%s quest=%u event=%u action=%s", bot->GetName().c_str(),
                quest->GetQuestId(), uint32(eventId), action);
}

// #872: the #843 quest hub search keeps a per-bot "trip" flag; defined with the search further down.
namespace QuestHubSearch
{
void ClearTrip(Player* bot);
bool TakeTrip(Player* bot);
}  // namespace QuestHubSearch

// MoP-only data compensation. On an INCOMPLETE path the core's smoothing
// can append the raw, unreachable destination as the last point (PathGenerator::FindSmoothPath end-step 1 yd
// height test), so GetActualEndPosition() is a point in the air and the spline flies the bot straight to it.
// AC runs the same code, but its navmesh fails that height test where the MoP mesh passes it. Real smoothing
// steps are <= 4 yd, so a longer last step is the invented point: end on the last real point instead.
static G3D::Vector3 ReachableEndPosition(PathGenerator const& path)
{
    Movement::PointsArray const& points = path.GetPath();
    if ((path.GetPathType() & PATHFIND_INCOMPLETE) && points.size() >= 2)
    {
        G3D::Vector3 const& last = points[points.size() - 1];
        G3D::Vector3 const& prev = points[points.size() - 2];
        if ((last - prev).length() > 8.0f)
            return prev;
    }
    return path.GetActualEndPosition();
}

// #814 (MoP-only compensation, beyond AC): where MoveFarTo's stuck teleport puts a GO_GRIND bot. AC teleports to the
// raw destination (AC NewRpgBaseAction.cpp:121 `bot->TeleportTo(dest)`), and a grind cell's x, y AND z are each
// rounded to the 50-yd lattice (TravelMgr.cpp:504-507 lround(pos / 50); AC TravelMgr.cpp:4812-4829), so the bot lands
// up to 25 yd under the terrain or in the air. AC walks out of that spot: its core gives a player whose start point
// has no polygon a straight NORMAL|NOT_USING_PATH shortcut (AC PathGenerator.cpp:280-296, `creature ? CanFly() :
// true`) and MoveTo hands it to MovePoint. This core returns NOPATH for players there (PathGenerator.cpp:211-243) and
// the module refuses airborne segments (#747 MovementAction::PathIsWalkable), so the bot never moves again and 90 s
// later the stuck teleport fires a second time (w52: 49 of MoP's 236 stuck teleports started on a lattice point a
// previous teleport had left the bot on, 46 of them 6+ yd off the navmesh; AC 8 of 65). So the landing point is the
// water or ground surface under the cell, and the cell's z becomes that surface too: GO_GRIND's arrival test is AC's
// 3-D "< 10 yd" (NewRpgAction.cpp GrindArrivalDist), which the raw lattice z would never pass from the ground.
// Camp, quest and every other destination are exact spawn / POI points and keep AC's raw teleport.
static WorldPosition StuckTeleportTarget(Player* bot, NewRpgInfo& info, WorldPosition const& dest)
{
    auto* grind = std::get_if<NewRpgInfo::GoGrind>(&info.data);
    Map const* map = bot->GetMap();
    if (!grind || !map || dest.GetMapId() != bot->GetMapId() || grind->pos.GetMapId() != dest.GetMapId() ||
        std::fabs(grind->pos.GetPositionX() - dest.GetPositionX()) > 0.1f ||
        std::fabs(grind->pos.GetPositionY() - dest.GetPositionY()) > 0.1f)
        return dest;

    float const x = dest.GetPositionX();
    float const y = dest.GetPositionY();
    float const z = dest.GetPositionZ();
    // A flyer's GrindMoveTarget is already on the ground: a surface within 3 yd under the point keeps it.
    float const local = map->GetWaterOrGroundLevel(x, y, z, nullptr, false);
    if (local > INVALID_HEIGHT && std::fabs(local - z) <= 3.0f)
        return dest;

    // Lattice rounding is at most 25 yd: take the water or ground surface found from 30 yd above the cell.
    float surface =
        map->GetWaterOrGroundLevel(x, y, z + 30.0f, nullptr, false);
    // #732: a surface more than 30 yd under the cell (the cell centre hangs over a drop: w54 Castinon at Hyjal
    // (5000,-2700,1500)) is still ground, and with nothing found from 30 yd above (the cell centre is inside a hill)
    // the top terrain or water surface is - AC's quest-POI z rule (NewRpgAction.cpp DoIncompleteQuest, MAX_HEIGHT).
    // The raw lattice point used to be kept in both cases: the bot hung in the air or in the rock, every path from
    // there failed, and the next stuck teleport started from it (w54: 9 of MoP's 175 started on a raw lattice z,
    // Castinon's 1500 among them). The water level only counts next to a valid terrain height (Map::GetWaterLevel
    // answers 0 when the grid is missing).
    if (surface <= INVALID_HEIGHT)
    {
        float const top = map->GetHeight(bot->GetPhaseMask(), x, y, MAX_HEIGHT);
        if (top > INVALID_HEIGHT)
            surface = std::max(top, map->GetWaterLevel(x, y));
    }
    if (surface <= INVALID_HEIGHT)
        return dest;

    WorldPosition const landing(dest.GetMapId(), x, y, surface + 0.5f, dest.GetOrientation());
    grind->pos = landing;
    return landing;
}

// #814 (beyond AC; the same gap is latent in AC: w52 Navlok, w54 Nore). MoveFarTo paths a flying bot over the ground
// navmesh like a walker. More than 7 yd above the mesh (or 50 yd, or off every polygon) PathGenerator answers a
// flyer with a NOT_USING_PATH shortcut (BuildPolyPath farFromPoly + CanFly) or, on this core, NOPATH for a player,
// and typeOk refuses both; on a roof or peak navmesh island the INCOMPLETE ends never close the gap. Either way the
// flyer hovers until the 90 s stuck teleport: 16 of the 36 probed MoP stuck teleports in w52 and 3 of 14 in w54
// were flying bots, most of them frozen in place for the 2 min before (AC 3 of 16). MoP bots fly from level 60 on
// every continent and in Pandaria (probe IsFlying 8.5% vs AC 2.2%, w54), so MoP pays this far more often. MoveTo
// flies a flyer in a straight line (generatePath = !IsFlying()), so the leg is pathFinderDis straight toward the
// destination, its end kept 3 yd over the terrain / water top there (the AC quest-POI MAX_HEIGHT height rule).
static bool FlyLegTarget(Player* bot, WorldPosition const& dest, float legDis, float& lx, float& ly, float& lz)
{
    float const bx = bot->GetPositionX();
    float const by = bot->GetPositionY();
    float const bz = bot->GetPositionZ();
    float const dist = bot->GetExactDist(&dest);
    Map const* map = bot->GetMap();
    if (!map || dist < 1.0f)
        return false;

    float const t = std::min(1.0f, legDis / dist);
    lx = bx + (dest.GetPositionX() - bx) * t;
    ly = by + (dest.GetPositionY() - by) * t;
    lz = bz + (dest.GetPositionZ() - bz) * t;
    float const top = map->GetHeight(bot->GetPhaseMask(), lx, ly, MAX_HEIGHT);
    if (top > INVALID_HEIGHT)
        lz = std::max(lz, std::max(top, map->GetWaterLevel(lx, ly)) + 3.0f);
    return true;
}

// BT-251 (MovePathMath.h): the end of the next leg of a long walk, up to LEG_YARDS along the real route. The route
// comes from the corner (straight) path, whose 74-point cap counts turns, not 4 yd steps. False when there is no route
// or it brings the bot no closer (MoveFarTo then tries the smoothed path and the cone step as before).
static bool LongLegTarget(Player* bot, WorldPosition const& dest, float botToDest, G3D::Vector3& leg)
{
    PathGenerator corridor(bot);
    corridor.SetUseStraightPath(true);
    corridor.CalculatePath(dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ());
    PathType const type = corridor.GetPathType();
    if (!(type & (PATHFIND_NORMAL | PATHFIND_INCOMPLETE)) || (type & (PATHFIND_NOPATH | PATHFIND_SHORT)))
        return false;

    bool cut = false;
    if (!MovePathMath::PointAlong(corridor.GetPath(), MovePathMath::LEG_YARDS, leg, cut))
        return false;
    if (cut)
    {
        // Between two corners the z is a straight line; put the point on the ground under it.
        Map const* map = bot->GetMap();
        float const ground = map ? map->GetHeight(bot->GetPhaseMask(), leg.x, leg.y, leg.z + 10.0f, true, 30.0f)
                                 : INVALID_HEIGHT;
        if (ground <= INVALID_HEIGHT)
            return false;
        leg.z = ground;
    }
    return MovePathMath::LegMakesProgress(dest.GetExactDist(leg.x, leg.y, leg.z), botToDest);
}

// MoP keeps quest progress per QuestObjective, but quest_poi.ObjectiveIndex keeps the 3.3.5 layout that AC's
// GetQuestPOIPosAndObjectiveIdx uses: creature/GO objectives are slots 0-3 and item objectives are
// QUEST_OBJECTIVES_COUNT (4) + item slot. PORT: SkyFire's QuestObjective::Index counts across all objective types,
// and its quest_poi data uses 4 + that index for items (checked on the world database 2026-11-02: an item objective
// at index 2 has its POI at 6). Without this no item-objective POI ever matched and bots dropped every collect-item
// quest right after accepting it.
static int32 LegacyPoiIndex(QuestObjective const& objective)
{
    return objective.Type == QUEST_OBJECTIVE_ITEM ? 4 + int32(objective.Index) : int32(objective.Index);
}

bool NewRpgBaseAction::MoveFarTo(WorldPosition dest)
{
    if (dest == WorldPosition())
        return false;

    // Don't start a ground move while the bot is on a taxi: the MovePoint issued
    // below would fight the active flight spline. Returning true consumes the tick
    // instead of returning false, because the callers of MoveFarTo fall through to
    // MoveRandomNear, which is also a ground move.
    if (bot->IsInFlight())
        return true;

    NewRpgInfo& info = botAI->GetRpgInfo();
    // BT-892: a destination the loop guard holds from here is not walked at again. The task ends at once (no pause:
    // the guard paused the bot when it tripped) and the next status draw picks other work.
    if (LoopGuardHeld(dest))
    {
        SF_LOG_DEBUG("playerbots", "[LOOPGUARD] bot=%s refuses a walk to the held goal (%.1f,%.1f,%.1f) map=%u from (%.1f,%.1f,%.1f)",
                     bot->GetName().c_str(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(),
                     dest.GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (HandInTripOwns(dest))
        {
            if (botAI->GetHandInTrip().flightActive) HandInFlightFallback("master approach held");
            else FailHandInTrip(QuestRetryPolicy::STUCK_ON_THE_WAY);
        }
        else
        {
            if (AuctionTripOwns(dest))
                EndAuctionTrip("abandoned: loop guard");
            info.ChangeToIdle();
        }
        return true;
    }
    bool const newMove = dest != info.moveFarPos || info.moveFarSerial != info.serial ||
                         info.moveFarMap != bot->GetMapId();
    if (newMove)
    {
        // clear stuck information if it's a new dest
        info.SetMoveFarTo(dest);
        info.moveFarMap = bot->GetMapId();
    }
    ++info.moveFarCalls;

    // #218 (BEYOND AC, MoP only - NewRpgRoamTransport.h): a destination on another continent (only the #218 camp
    // pick makes one; AC never leaves the map) or a trip already running is driven over the travel graph by boat,
    // zeppelin, elevator, tram, flight path or portal. Everything else falls through to AC's code unchanged.
    if (RoamTransport::Enabled() && !botAI->GetHandInTrip().flightActive)
    {
        bool const crossMap = dest.GetMapId() != bot->GetMapId();
        bool const auctionTrip = AuctionTripOwns(dest);
        uint32 const serialBefore = info.serial;
        int32 const trip = RoamTransportMove(dest, crossMap, false);
        if (auctionTrip && !AuctionTripOwns(dest))
            return true;
        // BT-892: the task ended inside the trip (a loop guard pause or recovery, a failed hand-in): no fallback walk.
        if (info.serial != serialBefore && (info.GetStatus() == RPG_REST || info.GetStatus() == RPG_IDLE))
            return true;
        if (trip >= 0)
        {
            info.moveFarExit = MoveFarTrace::Exit::RoamTrip;
            return trip != 0;
        }
        if (crossMap)
        {
            // No route (or the trip was abandoned): walking cannot reach another map, so drop the objective the way
            // AC drops a status it cannot serve (back to IDLE, a fresh roll on the next status update).
            if (auctionTrip) EndAuctionTrip("abandoned: no route to destination map");
            info.ChangeToIdle();
            return true;
        }
    }

    // Long quest trips can benefit from a transport route before a ground walk stalls.
    if (newMove && RoamTransport::Enabled() && !botAI->GetHandInTrip().flightActive && dest.GetMapId() == bot->GetMapId() &&
        bot->GetExactDist(&dest) > 2000.0f &&
        (AuctionTripOwns(dest) || HandInTripOwns(dest) || ItemFetchOwns(dest) || InteractTripOwns(dest) || ExploreTripOwns(dest)))
    {
        bool const auctionTrip = AuctionTripOwns(dest);
        uint32 const serialBefore = info.serial;
        int32 const trip = RoamTransportMove(dest, true, true);
        if (auctionTrip && !AuctionTripOwns(dest))
            return true;
        if (info.serial != serialBefore && (info.GetStatus() == RPG_REST || info.GetStatus() == RPG_IDLE))
            return true;
        if (trip >= 0)
        {
            info.moveFarExit = MoveFarTrace::Exit::RoamTrip;
            return trip != 0;
        }
    }

    uint32 const activeNow = botAI->GetQuestClockMs();
    float const disToDest = bot->GetDistance(dest);
    if (disToDest + 5.0f < info.nearestMoveFarDis)
    {
        info.nearestMoveFarDis = disToDest;
        info.stuckTs = activeNow;
        info.stuckAttempts = 0;
        QuestMoveProgress::DestinationProgress(info.moveFarProgress, activeNow);
    }

    // Track the fixed endpoint of the current movement leg, including while waiting for the spline.
    LastMovement& progressMove = AI_VALUE(LastMovement&, "last movement");
    if (bot->isMoving() && progressMove.lastMoveToMapId == bot->GetMapId() &&
        QuestMoveProgress::LegProgress(info.moveFarProgress, progressMove.lastMoveToX, progressMove.lastMoveToY,
                                       progressMove.lastMoveToZ,
                                       bot->GetExactDist(progressMove.lastMoveToX, progressMove.lastMoveToY,
                                                         progressMove.lastMoveToZ), activeNow))
    {
        info.stuckTs = activeNow;
        info.stuckAttempts = 0;
    }

    // performance optimization
    if (IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL))
    {
        info.moveFarExit = MoveFarTrace::Exit::WaitingLastMove;
        return false;
    }

    // Let previously committed movement finish before recomputing.
    //
    // MoveTo internally caps its stored delay at maxWaitForMove
    // (default 5s), but a long path (200+ yd routed around a
    // mountain) takes 30+ seconds to walk. After 5s
    // IsWaitingForLastMove returns false and MoveFarTo re-enters.
    // Without this gate, MoveTo would call mm->Clear() and
    // reissue MovePoint from the new bot position - and from a new
    // position mmap's partial-path endpoint often differs, so the
    // bot gets clobbered mid-walk and ends up oscillating
    // around an unreachable destination.
    //
    // If the bot is still actively walking toward its last
    // committed point on the same map, just let the current spline
    // finish. The stuck counter below continues to track real
    // progress toward dest and triggers teleport recovery if the
    // committed paths genuinely aren't closing the gap.
    {
        LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
        if (bot->isMoving() && lastMove.lastMoveToMapId == bot->GetMapId())
        {
            float remaining = bot->GetExactDist(lastMove.lastMoveToX, lastMove.lastMoveToY, lastMove.lastMoveToZ);
            // BT-790: the core reports "moving" while any movement flag is set, also after a spline that ended or was
            // cut without clearing it. A move that has not changed the bot's position for 15 s is not running: clear it
            // and go on to the stuck check and a new leg instead of returning for ever.
            if (remaining > 10.0f &&
                !StaleMovePolicy::Stale(info.moveFarStale, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                                        getMSTime()))
            {
                info.moveFarExit = MoveFarTrace::Exit::LetRunFinish;
                return true;
            }
            if (remaining > 10.0f)
            {
                ++info.moveFarStaleResets;
                info.moveFarExit = MoveFarTrace::Exit::StaleRunReset;
                bot->StopMoving();
                bot->GetMotionMaster()->Clear();
                lastMove.clear();
            }
        }
        else
            StaleMovePolicy::NotMoving(info.moveFarStale);
    }

    // stuck check
    // BT-230: "no progress for so long" counts active time (QuestClockPolicy.h). A rotating bot stands still between its
    // activity windows, so on the wall clock five failed tries in one window already read as 90 s stuck.
    // #218 (BEYOND AC, MoP only): 30 s without progress, try the travel graph once (per destination per 10 min). A
    // route with an elevator / tram / boat / zeppelin / flight / portal leg is followed instead of waiting for AC's
    // 90 s stuck teleport below; a plain walking route changes nothing and AC's check runs as before.
    // #847/#846 (w87): one stuck attempt is enough - a resting city bot ticks rarely and each attempt is a 30-40 s AC walk,
    // so '>= 4' started the trip only after ~250 s although the 30 s no-progress condition was met at ~69 s.
    if (RoamTransport::Enabled() && !botAI->GetHandInTrip().flightActive && disToDest + 5.0f >= info.nearestMoveFarDis && info.stuckAttempts >= 1 &&
        activeNow - info.stuckTs >= 30 * IN_MILLISECONDS)
    {
        uint32 const serialBefore = info.serial;
        int32 const trip = RoamTransportMove(dest, true, true);
        if (info.serial != serialBefore && (info.GetStatus() == RPG_REST || info.GetStatus() == RPG_IDLE))
            return true;
        if (trip >= 0)
        {
            info.stuckTs = activeNow;
            info.stuckAttempts = 0;
            return trip != 0;
        }
    }
    if (++info.stuckAttempts >= 5 && activeNow - info.stuckTs >= stuckTime)
    {
        // No meaningful progress toward dest for `stuckTime`: fall
        // back to teleporting directly so the bot can get on with
        // its RPG objective instead of oscillating indefinitely.
        info.stuckTs = activeNow;
        info.stuckAttempts = 0;
        info.moveFarExit = MoveFarTrace::Exit::StuckFail;
        // BT-210 (owner rule: no teleport on a quest trip): a stuck hand-in trip fails and is retried later.
        if (AuctionTripOwns(dest))
        {
            EndAuctionTrip("abandoned: stuck on the way");
            info.ChangeToIdle();
            return true;
        }
        if (HandInTripOwns(dest))
        {
            if (botAI->GetHandInTrip().flightActive)
                HandInFlightFallback("walk to master stalled");
            else
                FailHandInTrip("stuck on the way");
            return true;
        }
        if (ItemFetchOwns(dest))
        {
            FailItemFetch("stuck on the way");
            return true;
        }
        if (InteractTripOwns(dest))
        {
            FailInteractTrip("stuck on the way");
            return true;
        }
        if (ExploreTripOwns(dest))
        {
            FailExploreTrip("stuck on the way");
            return true;
        }
        // BT-019 (owner 2026-11-08): only a bot no real player can see takes the teleport; a seen one gives up this
        // move, and its status picks the next objective.
        if (botAI->HasPlayerNearby(bot->GetMap()->GetVisibilityRange()))
            return false;
        // #814: the logged "to" stays the destination (the field counters key on it); the landing z is logged apart,
        // and fly=1 marks a bot that was flying (the field run splits the count by flying vs ground).
        WorldPosition const landing = StuckTeleportTarget(bot, info, dest);
        SF_LOG_DEBUG("playerbots",
            "[New RPG] Teleport %s from (%f,%f,%f,%u) to (%f,%f,%f,%u) as it stuck when moving far - Zone: %u landz=%.1f fly=%d",
            bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId(),
            dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), dest.GetMapId(), bot->GetZoneId(),
            landing.GetPositionZ(), bot->IsFlying() ? 1 : 0);
        bot->RemoveAurasWithInterruptFlags(
            SpellAuraInterruptFlags(AURA_INTERRUPT_FLAG_TELEPORTED | AURA_INTERRUPT_FLAG_CHANGE_MAP));
        return bot->TeleportTo(landing);
    }

    float dis = bot->GetExactDist(&dest);

    // #814 (beyond AC, see FlyLegTarget): one straight flight leg toward dest for a flying bot.
    auto flyLeg = [&](char const* why) -> bool
    {
        float lx = 0.0f, ly = 0.0f, lz = 0.0f;
        if (!FlyLegTarget(bot, dest, pathFinderDis, lx, ly, lz))
            return false;
        if (sPlayerbotAIConfig->debugBotNames.count(bot->GetName()) || BotScenario::WantsTrail(bot))
            SF_LOG_DEBUG("playerbots", "[MOVEFAR] %s fly from (%.1f,%.1f,%.1f) to (%.1f,%.1f,%.1f) (map %u) why=%s",
                         bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), lx, ly,
                         lz, bot->GetMapId(), why);
        return MoveTo(bot->GetMapId(), lx, ly, lz, false, false, false, true);
    };
    // A flyer that made no 5-yd progress for 30 s (it crawls on a roof / peak island) leaves it in a straight line.
    if (bot->IsFlying() && dis >= pathFinderDis && info.stuckAttempts >= 3 &&
        activeNow - info.stuckTs >= 30 * IN_MILLISECONDS)
        return flyLeg("stuck");

    if (dis < pathFinderDis)
    {
        info.moveFarExit = MoveFarTrace::Exit::Direct;
        if (sPlayerbotAIConfig->debugBotNames.count(bot->GetName()) || BotScenario::WantsTrail(bot))
            SF_LOG_DEBUG("playerbots",
                     "[MOVEFAR] %s direct from (%.1f,%.1f,%.1f) to (%.1f,%.1f,%.1f) (map %u)",
                     bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                     dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), bot->GetMapId());
        return MoveTo(dest.GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), false, false,
                      false, true);
    }

    // BT-251: a far destination is walked along its real route, one LEG_YARDS leg at a time. The smoothed path below
    // answers PATHFIND_SHORT for any route over about 250 yd, and the cone step then zig-zagged the bot over the hills.
    if (dis > MovePathMath::LONG_TRIP_YARDS && !bot->IsFlying())
    {
        G3D::Vector3 leg;
        if (LongLegTarget(bot, dest, disToDest, leg) &&
            MoveTo(bot->GetMapId(), leg.x, leg.y, leg.z, false, false, false, true))
        {
            info.moveFarExit = MoveFarTrace::Exit::LongLeg;
            if (sPlayerbotAIConfig->debugBotNames.count(bot->GetName()) || BotScenario::WantsTrail(bot))
                SF_LOG_DEBUG("playerbots", "[MOVEFAR] %s route leg from (%.1f,%.1f,%.1f) to (%.1f,%.1f,%.1f) (map %u)",
                             bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                             leg.x, leg.y, leg.z, bot->GetMapId());
            return true;
        }
    }

    // PORT: SkyFire's PathGenerator has no PATHFIND_FARFROMPOLY; a start or end far from the mesh gives NOPATH,
    // SHORTCUT or NOT_USING_PATH there, which stay refused.
    const uint32 typeOk = PATHFIND_NORMAL | PATHFIND_INCOMPLETE;

    // Primary strategy: ask mmap for a route to the TRUE destination.
    // If mmap can reach it directly (PATHFIND_NORMAL) or partially
    // (PATHFIND_INCOMPLETE - destinations beyond the smooth-path cap,
    // or where local geometry blocks the final step), walk to the furthest
    // reachable waypoint mmap computed. This lets bots follow the real
    // route around obstacles (mountains, cave walls, cliffs) instead of
    // trying to cut straight through. The spline system walks the whole
    // returned path smoothly, so subsequent ticks early-out via
    // IsWaitingForLastMove and no further PathGenerator calls fire until
    // the bot arrives.
    {
        PathGenerator path(bot);
        path.CalculatePath(dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ());
        PathType type = path.GetPathType();
        info.moveFarPathType = int32(type);
        // BT-251: a winding route (a town's streets) can pass the smoothed path's cap from under LONG_TRIP_YARDS too.
        if ((type & PATHFIND_SHORT) && !bot->IsFlying())
        {
            G3D::Vector3 leg;
            if (LongLegTarget(bot, dest, disToDest, leg) &&
                MoveTo(bot->GetMapId(), leg.x, leg.y, leg.z, false, false, false, true))
            {
                info.moveFarExit = MoveFarTrace::Exit::LongLeg;
                return true;
            }
        }
        bool canReach = !(type & (~typeOk));
        if (canReach)
        {
            G3D::Vector3 const endPos = ReachableEndPosition(path);
            // Only commit if the mmap endpoint actually makes progress
            // toward the destination. For pathological INCOMPLETE
            // results (e.g. disconnected polys that still report
            // INCOMPLETE) the endpoint can land right under the bot;
            // fall through to cone sampling in that case.
            float endDistToDest = dest.GetExactDist(endPos.x, endPos.y, endPos.z);
            if (endDistToDest + 5.0f < disToDest)
            {
                if (sPlayerbotAIConfig->debugBotNames.count(bot->GetName()) || BotScenario::WantsTrail(bot))
                    SF_LOG_DEBUG("playerbots",
                             "[MOVEFAR] %s commit from (%.1f,%.1f,%.1f) to (%.1f,%.1f,%.1f) type %u points %u (map %u)",
                             bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                             endPos.x, endPos.y, endPos.z, uint32(type), uint32(path.GetPath().size()), bot->GetMapId());
                info.moveFarExit = MoveFarTrace::Exit::Route;
                return MoveTo(bot->GetMapId(), endPos.x, endPos.y, endPos.z, false, false, false, true);
            }
        }
    }

    // Fallback: mmap couldn't route to the destination. Sample the
    // forward cone for a reachable stepping stone so the bot keeps
    // moving and can try again from a new vantage point. Cap at 2
    // samples - we already spent one PathGenerator call above and at
    // thousands of bots every extra CalculatePath matters.
    float minDelta = M_PI;
    const float x = bot->GetPositionX();
    const float y = bot->GetPositionY();
    const float z = bot->GetPositionZ();
    const float baseAngle = bot->GetAngle(&dest);
    float rx, ry, rz;
    bool found = false;
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        float delta = (rand_norm() - 0.5f) * static_cast<float>(M_PI);  // +/-pi/2, forward cone
        float sampleDis = (0.5f + rand_norm() * 0.5f) * pathFinderDis;
        float angle = baseAngle + delta;
        float dx = x + cos(angle) * sampleDis;
        float dy = y + sin(angle) * sampleDis;
        float dz = z + 0.5f;
        PathGenerator path(bot);
        path.CalculatePath(dx, dy, dz);
        PathType type = path.GetPathType();
        info.moveFarPathType = int32(type);
        bool canReach = !(type & (~typeOk));

        if (canReach && fabs(delta) <= minDelta)
        {
            found = true;
            // #61: a cone sample in the air over a valley
            // gives the same degenerate INCOMPLETE [bot, sample] path as the primary branch above.
            G3D::Vector3 const endPos = ReachableEndPosition(path);
            rx = endPos.x;
            ry = endPos.y;
            rz = endPos.z;
            minDelta = fabs(delta);
        }
    }
    if (found)
    {
        if (sPlayerbotAIConfig->debugBotNames.count(bot->GetName()) || BotScenario::WantsTrail(bot))
            SF_LOG_DEBUG("playerbots", "[MOVEFAR] %s cone from (%.1f,%.1f,%.1f) to (%.1f,%.1f,%.1f) (map %u)",
                         bot->GetName().c_str(), x, y, z, rx, ry, rz, bot->GetMapId());
        info.moveFarExit = MoveFarTrace::Exit::Cone;
        return MoveTo(bot->GetMapId(), rx, ry, rz, false, false, false, true);
    }
    // #814: no ground path from where the flyer hovers - fly instead of waiting for the stuck teleport.
    if (bot->IsFlying())
        return flyLeg("nopath");
    info.moveFarExit = MoveFarTrace::Exit::NoMove;
    return false;
}

bool NewRpgBaseAction::MoveRandomNear(float moveStep, MovementPriority priority)
{
    if (IsWaitingForLastMove(priority))
        return false;

    Map* map = bot->GetMap();
    const float x = bot->GetPositionX();
    const float y = bot->GetPositionY();
    const float z = bot->GetPositionZ();

    // Previously: attempts = 1. A single random sample often landed in
    // water / blocked geometry / unreachable poly, the function returned
    // false, and the caller had no fallback - bot stood still. Retry a
    // handful of times with a fresh distance each loop so a bad roll
    // doesn't lock the bot in place.
    float bestHop = 0.0f, bestX = 0.0f, bestY = 0.0f, bestZ = 0.0f;  // longest clamped candidate (#61)
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        float distance, angle;
        // HARNESS-SPEC-botscenario-v2 G3.4: deterministic pick - a golden-angle sweep advanced by
        // the scenario's own pick counter instead of a random angle/distance, so repeated calls are
        // reproducible. No-op (false) unless a deterministic scenario is running for this bot.
        if (!BotScenario::NextRandomNearAngle(bot, moveStep, angle, distance))
        {
            distance = (0.4f + rand_norm() * 0.6f) * moveStep;
            angle = (float)rand_norm() * 2 * static_cast<float>(M_PI);
        }
        float dx = x + distance * cos(angle);
        float dy = y + distance * sin(angle);
        float dz = z;

        PathGenerator path(bot);
        path.CalculatePath(dx, dy, dz);
        PathType type = path.GetPathType();
        uint32 typeOk = PATHFIND_NORMAL | PATHFIND_INCOMPLETE;  // PORT: no PATHFIND_FARFROMPOLY on SkyFire (see MoveFarTo)
        bool canReach = !(type & (~typeOk));

        if (!canReach)
            continue;

        if (!BotCanReachPositionAndGetValidCoords(map, bot, dx, dy, dz))
            continue;

        if (map->IsInWater(dx, dy, dz))
            continue;

        // #61: CanReachPositionAndGetValidCoords clamps the target at the first navmesh wall, so in a
        // pocket every direction can come back as a 0-2 yd hop and the first one used to win. Keep a
        // clamped candidate only as a fallback and prefer one that keeps at least 0.4 x moveStep (the
        // shortest distance the random pick itself would choose). Shared latent bug, fixed identically
        // on both cores.
        float const hop = std::sqrt((dx - x) * (dx - x) + (dy - y) * (dy - y));
        if (hop < 0.4f * moveStep)
        {
            if (hop > bestHop)
            {
                bestHop = hop;
                bestX = dx;
                bestY = dy;
                bestZ = dz;
            }
            continue;
        }

        bool moved = MoveTo(bot->GetMapId(), dx, dy, dz, false, false, false, true, priority);
        if (moved)
        {
            BotScenario::LogTarget(bot, "rnd", nullptr, dx, dy, dz, moveStep);
            return true;
        }
    }

    if (bestHop > 0.0f && MoveTo(bot->GetMapId(), bestX, bestY, bestZ, false, false, false, true, priority))
    {
        BotScenario::LogTarget(bot, "rnd", nullptr, bestX, bestY, bestZ, moveStep);
        return true;
    }

    // #759 / #814 (beyond AC; latent in AC too, see FlyLegTarget): a flyer hovering more than 7 yd over the navmesh
    // gets only refused samples above (NOT_USING_PATH / NOPATH), so WANDER_RANDOM left it in the air until the status
    // timed out. Fly it straight down to the ground or water surface
    // under it (MoveTo flies a flyer in a straight line); from there the samples find the mesh again.
    if (bot->IsFlying() && map)
    {
        float const ground =
            map->GetWaterOrGroundLevel(x, y, z, nullptr, false);
        if (ground > INVALID_HEIGHT && z - ground > 3.0f &&
            MoveTo(bot->GetMapId(), x, y, ground + 0.5f, false, false, false, true, priority))
        {
            BotScenario::LogTarget(bot, "rnd", nullptr, x, y, ground + 0.5f, moveStep);
            return true;
        }
    }

    return false;
}

bool NewRpgBaseAction::PatrolNear(WorldPosition const& anchor, float leash, MovementPriority priority)
{
    if (IsWaitingForLastMove(priority))
        return false;

    Map* map = bot->GetMap();
    if (!map || anchor == WorldPosition() || anchor.GetMapId() != bot->GetMapId() || bot->IsFlying() ||
        BotIsSwimming(bot))
        return MoveRandomNear(leash, priority);

    float const bx = bot->GetPositionX();
    float const by = bot->GetPositionY();
    float const bz = bot->GetPositionZ();
    if (RoamPolicy::OutsideLeash(bot->GetExactDist2d(anchor.GetPositionX(), anchor.GetPositionY()), leash) &&
        MoveTo(bot->GetMapId(), anchor.GetPositionX(), anchor.GetPositionY(), anchor.GetPositionZ(), false, false, false,
               true, priority))
        return true;

    for (int attempt = 0; attempt < 6; ++attempt)
    {
        float const angle = float(rand_norm()) * 2.0f * float(M_PI);
        float const radius = RoamPolicy::AnchorRadius(leash, float(rand_norm()));
        float const x = anchor.GetPositionX() + radius * std::cos(angle);
        float const y = anchor.GetPositionY() + radius * std::sin(angle);
        float const horizontal = std::sqrt((x - bx) * (x - bx) + (y - by) * (y - by));
        if (horizontal < RoamPolicy::MIN_HOP_YARDS)
            continue;
        float const z = map->GetHeight(bot->GetPhaseMask(), x, y, std::max(bz, anchor.GetPositionZ()) + 10.0f, true, 40.0f);
        if (z <= INVALID_HEIGHT || map->IsInWater(x, y, z))
            continue;

        PathGenerator path(bot);
        path.CalculatePath(x, y, z);
        if (path.GetPathType() != PATHFIND_NORMAL)
            continue;
        Movement::PointsArray const& points = path.GetPath();
        std::vector<float> heights;
        heights.reserve(points.size());
        float walked = 0.0f;
        for (size_t i = 0; i < points.size(); ++i)
        {
            heights.push_back(points[i].z);
            if (i)
                walked += (points[i] - points[i - 1]).length();
        }
        if (!RoamPolicy::StepTerrainOk(horizontal, RoamPolicy::TotalClimb(heights), walked))
            continue;

        if (MoveTo(bot->GetMapId(), x, y, z, false, false, false, true, priority))
        {
            BotScenario::LogTarget(bot, "patrol", nullptr, x, y, z, leash);
            return true;
        }
    }

    // A pocket or a slope where nothing qualifies: a plain short step so the bot does not freeze.
    return MoveRandomNear(RoamPolicy::MIN_HOP_YARDS, priority);
}

bool NewRpgBaseAction::ForceToWait(uint32 duration, MovementPriority priority)
{
    AI_VALUE(LastMovement&, "last movement")
        .Set(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetOrientation(),
             duration, priority);
    return true;
}

/* ---------------------------------------------------------------------------------------------
 * NPC / quest interaction (ported from AC NewRpgBaseAction.cpp)
 *
 * This is what makes bots walk NPC to NPC, take and hand in quests, and head for quest
 * objectives, rather than only wandering. Two deliberate differences from upstream:
 *
 *  - Upstream drives quest accept / reward / abandon by hand-building CMSG packets and feeding
 *    them to the session handlers. Those packets are bit-packed on 5.4.8 (see
 *    QuestHandler.cpp), and CMSG_QUEST_GIVER_CHOOSE_REWARD now carries an *item id* rather than a
 *    choice index. Calling the Player methods the handlers themselves call is both faithful in
 *    effect and immune to packet-layout drift.
 *  - MoP replaced the fixed RequiredNpcOrGo/RequiredItem arrays with the QuestObjective list, so
 *    objective progress is read through BotIsQuestObjectiveComplete and the POI entries are
 *    matched on QuestObjective::Index (LegacyPoiIndex).
 * --------------------------------------------------------------------------------------------- */

bool NewRpgBaseAction::MoveWorldObjectTo(BotGuid guid, float distance)
{
    if (IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL))
        return false;

    WorldObject* object = botAI->GetWorldObject(guid);
    if (!object)
        return false;

    float x = object->GetPositionX();
    float y = object->GetPositionY();
    float z = object->GetPositionZ();
    uint32 mapId = object->GetMapId();
    float angle = 0.f;

    if (!object->ToUnit() || !object->ToUnit()->isMoving())
        angle = object->GetAngle(bot) + (static_cast<float>(M_PI) * irand(-25, 25) / 100.0f);  // towards the target
    else
        angle = object->GetOrientation() +
                (static_cast<float>(M_PI) * irand(-25, 25) / 100.0f);  // in front of a moving target

    float rnd = rand_norm();
    x += cos(angle) * distance * rnd;
    y += sin(angle) * distance * rnd;

    // Source must be a Unit: Map::CheckCollisionAndGetValidCoords feeds it to PathGenerator, which
    // dereferences _sourceUnit. Passing a quest GameObject here crashed the worldserver (issue #62).
    if (!BotCheckCollisionAndGetValidCoords(object->GetMap(), bot, object->GetPositionX(), object->GetPositionY(),
                                                           object->GetPositionZ(), x, y, z))
    {
        x = object->GetPositionX();
        y = object->GetPositionY();
        z = object->GetPositionZ();
    }

    return MoveTo(mapId, x, y, z, false, false, false, true);
}

bool NewRpgBaseAction::InteractWithNpcOrGameObjectForQuest(BotGuid guid, bool* progressed)
{
    if (progressed)
        *progressed = false;
    WorldObject* object = ObjectAccessor::GetWorldObject(*bot, guid);
    if (!object || !bot->CanInteractWithQuestGiver(object))
        return false;

    bot->PrepareQuestMenu(guid);
    QuestMenu const& menu = bot->PlayerTalkClass->GetQuestMenu();
    if (menu.Empty())
        return true;

    bool accepted = false;  // #872
    bool turnedIn = false;  // BT-790
    for (uint32 idx = 0; idx < menu.GetMenuItemCount(); ++idx)
    {
        QuestMenuItem const& item = menu.GetItem(idx);
        Quest const* quest = sObjectMgr->GetQuestTemplate(item.QuestId);
        if (!quest)
            continue;

        QuestStatus const status = bot->GetQuestStatus(item.QuestId);

        if (status == QUEST_STATUS_NONE && !QuestRetryWaiting(item.QuestId) && bot->CanTakeQuest(quest, false) && bot->CanAddQuest(quest, false) &&
            IsQuestWorthDoing(quest) && IsQuestCapableDoing(quest))
        {
            bool const didAccept = AcceptQuest(quest, guid);
            accepted |= didAccept;
            if (didAccept)
                LogEventQuest(bot, quest, "accept");
            BroadcastHelper::BroadcastQuestAccepted(botAI, bot, quest);  // #322, AC NewRpgBaseAction.cpp:369
            botAI->GetRpgStatistic().questAccepted++;
            SF_LOG_DEBUG("playerbots", "[New RPG] %s accept quest %u", bot->GetName().c_str(), quest->GetQuestId());
        }

        if (status == QUEST_STATUS_COMPLETE && CanRewardQuestAC(bot, quest))
        {
            if (TurnInQuest(quest, guid))
            {
                turnedIn = true;
                LogEventQuest(bot, quest, "complete");
                // The same line as a turn-in by talking to the quest giver, so completions per bot-hour can be counted.
                SF_LOG_INFO("playerbots", "[QUEST] %s turns in %u %s (level %u)", bot->GetName().c_str(),
                            quest->GetQuestId(), quest->GetTitle().c_str(), bot->getLevel());
            }
            BroadcastHelper::BroadcastQuestTurnedIn(botAI, bot, quest);  // #322, AC NewRpgBaseAction.cpp:381
            botAI->GetRpgStatistic().questRewarded++;
            SF_LOG_DEBUG("playerbots", "[New RPG] %s turned in quest %u", bot->GetName().c_str(), quest->GetQuestId());
        }
    }

    if (progressed)
        *progressed = accepted || turnedIn;

    // #872, fix inside the #843 extension (BEYOND AC): a quest hub trip exists only to put a doable quest in the log.
    // Once the bot has taken one on that trip, end it at IDLE so AC's next draw sees DO_QUEST through AC's own check
    // (CheckRpgStatusAvailable). Before, the trip ran on as AC's GO_CAMP -> WANDER_NPC and the bot wandered the hub's
    // NPCs for statusWanderNpcDuration with the quest already in its log (w76: 5.8 % of all MoP time, npc_pp rows).
    // The trip flag is set only by the hub pick and cleared at every IDLE draw, so plain AC GO_CAMP / WANDER_NPC
    // statuses never end here.
    if (accepted)
    {
        NewRpgInfo& info = botAI->GetRpgInfo();
        NewRpgStatus const rpgStatus = info.GetStatus();
        if ((rpgStatus == RPG_GO_CAMP || rpgStatus == RPG_WANDER_NPC) && !BotScenario::IsStatusLocked(bot) &&
            QuestHubSearch::TakeTrip(bot))
        {
            SF_LOG_DEBUG("playerbots", "[New RPG] %s quest hub trip done (status %d) -> idle", bot->GetName().c_str(),
                         int(rpgStatus));
            info.ChangeToIdle();
        }
    }

    return true;
}

bool NewRpgBaseAction::CanInteractWithQuestGiver(Object* questGiver)
{
    // A variant of Player::CanInteractWithQuestGiver with the distance check removed and every
    // other check kept, so a bot can decide to walk to a quest giver it cannot yet reach.
    if (!questGiver)
        return false;

    switch (questGiver->GetTypeId())
    {
        case TypeID::TYPEID_UNIT:
        {
            BotGuid guid = questGiver->GetGUID();
            if (!guid)
                return false;

            if (!bot->IsInWorld() || bot->IsDuringRemoveFromWorld())
                return false;

            if (bot->IsInFlight())
                return false;

            Creature* creature = ObjectAccessor::GetCreatureOrPetOrVehicle(*bot, guid);
            if (!creature)
                return false;

            // Deathstate checks
            if (!bot->IsAlive() &&
                !(creature->GetCreatureTemplate()->type_flags & CREATURE_TYPEFLAGS_GHOST))
                return false;

            if (!creature->IsAlive() &&
                !(creature->GetCreatureTemplate()->type_flags & CREATURE_TYPEFLAGS_DEAD_INTERACT))
                return false;

            if (!creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER))
                return false;

            // not allow interaction under control
            if (creature->GetCharmerGUID())
                return false;

            if (creature->GetReactionTo(bot) <= REP_UNFRIENDLY)
                return false;

            return true;
        }
        case TypeID::TYPEID_GAMEOBJECT:
        {
            if (GameObject* go = bot->GetMap()->GetGameObject(questGiver->GetGUID()))
            {
                if (go->GetGoType() == GAMEOBJECT_TYPE_QUESTGIVER)
                {
                    // Players cannot interact with gameobjects that use the "Point" icon
                    if (go->GetGOInfo()->IconName == "Point")
                        return false;

                    return true;
                }
            }

            return false;
        }
        default:
            break;
    }

    return false;
}

bool NewRpgBaseAction::IsWithinInteractionDist(Object* questGiver)
{
    // The other half of Player::CanInteractWithQuestGiver: only the distance check.
    if (!questGiver)
        return false;

    switch (questGiver->GetTypeId())
    {
        case TypeID::TYPEID_UNIT:
        {
            BotGuid guid = questGiver->GetGUID();
            if (!guid)
                return false;

            Creature* creature = ObjectAccessor::GetCreatureOrPetOrVehicle(*bot, guid);
            if (!creature)
                return false;

            return creature->IsWithinDistInMap(bot, INTERACTION_DISTANCE);
        }
        case TypeID::TYPEID_GAMEOBJECT:
        {
            if (GameObject* go = bot->GetMap()->GetGameObject(questGiver->GetGUID()))
                return go->IsWithinDistInMap(bot, INTERACTION_DISTANCE);

            return false;
        }
        default:
            break;
    }

    return false;
}

bool NewRpgBaseAction::AcceptQuest(Quest const* quest, BotGuid guid)
{
    if (!quest)
        return false;

    Object* questGiver = ObjectAccessor::GetWorldObject(*bot, guid);
    if (!questGiver)
        return false;

    // BT-931 review: a quest the bot abandoned because its ender is gone is not taken again within the hold.
    auto const gone = botAI->GetQuestRetries().find(quest->GetQuestId());
    if (gone != botAI->GetQuestRetries().end() && QuestEnderGonePolicy::Gone(gone->second.goneAtMs, getMSTime()))
        return false;

    QuestRetryPolicy::OnQuestEvent(botAI->GetQuestRetries(), quest->GetQuestId(), QuestRetryPolicy::QuestEvent::Accepted);
    if (BugSquad::Enabled()) BugSquadChecks::OnQuestFinished(bot, quest->GetQuestId());
    BotAddQuestAndCheckCompletion(bot, quest, questGiver);
    return true;
}

// BT-791: the flight network as the data files give it, read once: the nodes of each continent that a faction can fly from
// and the hops between them (FarTripFlightPolicy.h). Which of them a bot knows is its own taxi mask, asked per call.
namespace FlightNetwork
{
struct Net
{
    // [0] Horde, [1] Alliance (TaxiNodesEntry::MountCreatureID).
    std::unordered_map<uint32, std::vector<FarTripFlightPolicy::Node>> nodesByMap[2];
    std::unordered_map<uint32, std::vector<uint32>> links;
};

Net const& Get()
{
    static Net const net = []
    {
        Net built;
        for (uint32 id = 0; id < sTaxiNodesStore.GetNumRows(); ++id)
        {
            TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(id);
            if (!node)
                continue;
            for (uint32 team = 0; team < 2; ++team)
                if (node->MountCreatureID[team])
                    built.nodesByMap[team][node->map_id].push_back({id, node->x, node->y});
        }
        for (uint32 i = 0; i < sTaxiPathStore.GetNumRows(); ++i)
            if (TaxiPathEntry const* path = sTaxiPathStore.LookupEntry(i))
                built.links[path->from].push_back(path->to);
        return built;
    }();
    return net;
}

std::vector<FarTripFlightPolicy::Node> const& NodesOf(Net const& net, Player* bot, uint32 map)
{
    static std::vector<FarTripFlightPolicy::Node> const none;
    auto const& byMap = net.nodesByMap[bot->GetTeam() == ALLIANCE ? 1 : 0];
    auto const found = byMap.find(map);
    return found == byMap.end() ? none : found->second;
}

// True when a flight path the bot knows covers the trip to the ender spawn. A node counts when it is in the bot's own taxi
// mask (a taxi cheater has them all); the answer is remembered per ender spot (FarTripFlightPolicy::CoveredMemo).
bool Covers(Player* bot, PlayerbotAI* botAI, QuestHandInPolicy::Spawn const& spawn, bool crossMap, uint32 now)
{
    return FarTripFlightPolicy::CoveredMemo(
        botAI->GetFlightCoverMemo(), now, bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), spawn.map, spawn.x,
        spawn.y,
        [&]
        {
            Net const& net = Get();
            auto const known = [bot](uint32 id) { return bot->isTaxiCheater() || bot->m_taxi.IsTaximaskNodeKnown(id); };
            std::vector<FarTripFlightPolicy::Node> const& nodes = NodesOf(net, bot, spawn.map);
            // Another continent: the route of boats and zeppelins is CrossMapRouteKnown's answer, asked before this; the
            // last leg needs a known node by the ender.
            if (crossMap)
                return FarTripFlightPolicy::EnderNodeKnown(nodes, spawn.x, spawn.y, known);
            return FarTripFlightPolicy::SameMapCovered(
                nodes, bot->GetPositionX(), bot->GetPositionY(), spawn.x, spawn.y, known,
                [&net](uint32 id) -> std::vector<uint32> const&
                {
                    static std::vector<uint32> const none;
                    auto const found = net.links.find(id);
                    return found == net.links.end() ? none : found->second;
                });
        });
}
}  // namespace FlightNetwork

// BT-787: the far hand-in trips that could not reach their ender, shared by all bots (FarTripBook.h).
namespace QuestFarTrips
{
std::mutex bookLock;
FarTripBook::Book book;

FarTripBook::Key KeyOf(QuestHandInPolicy::Spawn const& spawn)
{
    FarTripBook::Key key;
    key.gameObject = spawn.gameObject;
    key.spawnId = spawn.spawnId;
    return key;
}

bool Closed(QuestHandInPolicy::Spawn const& spawn)
{
    std::lock_guard<std::mutex> guard(bookLock);
    return book.Closed(getMSTime(), KeyOf(spawn));
}

bool NoteFailure(QuestHandInPolicy::Spawn const& spawn)
{
    std::lock_guard<std::mutex> guard(bookLock);
    return book.NoteFailure(getMSTime(), KeyOf(spawn));
}

void NoteSuccess(QuestHandInPolicy::Spawn const& spawn)
{
    std::lock_guard<std::mutex> guard(bookLock);
    book.NoteSuccess(KeyOf(spawn));
}
}  // namespace QuestFarTrips

bool NewRpgBaseAction::TurnInQuest(Quest const* quest, BotGuid guid)
{
    if (!quest)
        return false;

    uint32 const questId = quest->GetQuestId();

    if (bot->GetQuestRewardStatus(questId))
        return false;

    if (!bot->CanRewardQuest(quest, false))
        return false;

    Object* questGiver = ObjectAccessor::GetWorldObject(*bot, guid);
    if (!questGiver)
        return false;

    // On 5.4.8 the reward is identified by item id, not by choice index.
    uint32 rewardItemId = 0;
    if (quest->GetRewChoiceItemsCount() > 0)
    {
        uint32 bestIndex = BestRewardIndex(quest);
        rewardItemId = quest->RewardChoiceItemId[bestIndex];
    }

    if (!bot->CanRewardQuest(quest, rewardItemId, false))
    {
        // The base check above passed, so this refusal is the reward re-check (bag space for the reward item, or an
        // invalid reward choice): counted per check, as the other pick counters are (gear realism counter).
        GearStat::Bump(GearStat::Totals().handInBlockedBags);
        return false;
    }

    // PORT: SkyFire's PlayDistanceSound needs a target and plays to that player only; a bot has no client.
    bot->PlayDistanceSound(621, bot);
    bot->RewardQuest(quest, rewardItemId, questGiver);
    QuestRetryPolicy::OnQuestEvent(botAI->GetQuestRetries(), questId, QuestRetryPolicy::QuestEvent::Rewarded);
    if (BugSquad::Enabled()) BugSquadChecks::OnQuestFinished(bot, questId);
    QuestHandInPolicy::Trip& trip = botAI->GetHandInTrip();
    if (trip.active && trip.questId == questId)
    {
        // BT-443: a hand-in that needed a trip to another continent says so.
        SF_LOG_INFO("playerbots", "[QUEST] %s hands in %u %s after a %us trip%s", bot->GetName().c_str(), questId,
                    quest->GetTitle().c_str(), (botAI->GetQuestClockMs() - trip.startMs) / IN_MILLISECONDS,
                    trip.crossMap ? " from another continent" : "");
        if (FarHandInPolicy::IsFar(trip.startDist, trip.crossMap, sPlayerbotAIConfig->questFarHandInYards))
            QuestFarTrips::NoteSuccess(trip.ender);
        if (trip.startNoted)
            TripSpotBook::Forget(botAI->GetTripSpots(), trip.startMap, trip.startX, trip.startY);
        trip = QuestHandInPolicy::Trip();
    }
    return true;
}

uint32 NewRpgBaseAction::BestRewardIndex(Quest const* quest)
{
    if (!quest || quest->GetRewChoiceItemsCount() <= 1)
        return 0;

    // #531: AC NewRpgBaseAction.cpp:556-592 1:1. The issue #62 item-level stand-in is gone now that
    // "item usage" (strategy/value/ItemUsageValue.cpp) and StatsWeightCalculator (#188) exist. The
    // "item usage" qualifier is the item id as text - the fork's convention, as in
    // TalkToQuestGiverAction::BestRewards.
    ItemUsage bestUsage = ITEM_USAGE_NONE;
    for (uint32 i = 0; i < quest->GetRewChoiceItemsCount(); ++i)
    {
        ItemUsage usage = AI_VALUE2(ItemUsage, "item usage", std::to_string(quest->RewardChoiceItemId[i]));
        if (usage == ITEM_USAGE_EQUIP || usage == ITEM_USAGE_REPLACE)
            bestUsage = ITEM_USAGE_EQUIP;
        else if (usage == ITEM_USAGE_BAD_EQUIP && bestUsage != ITEM_USAGE_EQUIP)
            bestUsage = usage;
        else if (usage != ITEM_USAGE_NONE && bestUsage == ITEM_USAGE_NONE)
            bestUsage = usage;
    }

    StatsWeightCalculator calc(bot);
    uint32 best = 0;
    bool found = false;
    GearEarnPolicy::Reward bestReward;
    for (uint32 i = 0; i < quest->GetRewChoiceItemsCount(); ++i)
    {
        uint32 const itemId = quest->RewardChoiceItemId[i];
        ItemUsage usage = AI_VALUE2(ItemUsage, "item usage", std::to_string(itemId));
        if (usage != bestUsage && !(bestUsage == ITEM_USAGE_EQUIP && usage == ITEM_USAGE_REPLACE))
            continue;
        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemId);
        GearEarnPolicy::Reward candidate{calc.CalculateItem(itemId), proto && bot->CanUseItem(proto) == EQUIP_ERR_OK && proto->InventoryType != INVTYPE_NON_EQUIP,
                                         proto ? proto->ItemLevel : 0, proto ? proto->SellPrice : 0};
        if (!found || GearEarnPolicy::BetterReward(candidate, bestReward))
        {
            found = true;
            best = i;
            bestReward = candidate;
        }
    }

    return best;
}

// BT-231: the low-level half of IsQuestWorthDoing alone (the player-adjusted level against the core's hide diff), for
// the choices that should not care about daily or event status.
static bool BotQuestIsLowLevel(Player* bot, Quest const* quest)
{
    return int32(bot->getLevel()) > bot->GetQuestLevel(quest) + int32(sWorld->getIntConfig(CONFIG_QUEST_LOW_LEVEL_HIDE_DIFF));
}

bool NewRpgBaseAction::IsQuestWorthDoing(Quest const* quest)
{
    if (!quest)
        return false;

    // taxi-quest-stage-design.md G-Q1 / AC parity (AC NewRpgBaseAction.cpp:597): use the
    // player-adjusted quest level (Player::GetQuestLevel, Player.h:1697 - falls back to the bot's own
    // level when the quest scales, GetQuestLevel() < 0) instead of the raw template level. 1956 MoP
    // quests have QuestLevel == -1; with the raw value every one of them read as "quest level -1",
    // which is always <= bot level - LowLevelHideDiff and therefore never worth doing.
    bool isLowLevelQuest =
        int32(bot->getLevel()) > (bot->GetQuestLevel(quest) + sWorld->getIntConfig(CONFIG_QUEST_LOW_LEVEL_HIDE_DIFF));

    if (isLowLevelQuest)
        return false;

    // BT-152: this core's ordinary daily storage is disabled, so its daily check cannot enforce a cooldown.
    // Weekly status is maintained by the core and CanTakeQuest checks it along with all player requirements.
    bool const seasonal = IsEventQuest(quest);
    bool const cooldownClear = !quest->IsDaily() && (!quest->IsWeekly() || bot->SatisfyQuestWeek(quest, false));
    return BotEventQuestPolicy::Allowed(seasonal, EventQuestActiveId(quest) != 0, quest->IsRepeatable(),
                                        quest->IsDaily(), quest->IsWeekly(), cooldownClear);
}

bool NewRpgBaseAction::IsQuestCapableDoing(Quest const* quest)
{
    if (!quest)
        return false;

    // G-Q1 / AC parity (AC NewRpgBaseAction.cpp:613): same player-adjusted level as IsQuestWorthDoing.
    if (int32(bot->getLevel()) + 3 < bot->GetQuestLevel(quest))
        return false;

    // NOTE (issue #62): do NOT test QuestType here. On 5.4.8 QuestType is a UI grouping
    // (0 turn-in, 1 with-max-level, 2 NORMAL, 3 task, 4/5 in-progress), not the WotLK
    // normal/elite/dungeon/pvp enum. "GetQuestType() != 0" therefore rejected 16077 of the 18028
    // quests in the world DB - every normal quest - so no bot ever took one (measured: quest
    // 25452 at level 36 came back worth=1 capable=0). Group content is filtered by suggested
    // players instead.
    // AC parity: AC's "quest->GetType() != 0" reads the QuestInfoID column (quest_template column 5 on
    // AC), i.e. group/dungeon/raid/pvp/escort/heroic quests. The same column exists on 5.4.8 (plus
    // scenario 98 / account 102), so the elite/dungeon filter is kept through Quest::GetType() (LoA's GetQuestInfoID()).
    if (quest->GetType() != 0)
        return false;

    if (quest->GetSuggestedPlayers() >= 2)
        return false;

    return true;
}

// Mirrors WorldSession::HandleQuestLogRemoveQuest, including timed and item cleanup.
bool NewRpgBaseAction::DropQuest(uint32 questId, bool evenComplete)
{
    if (!evenComplete && bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE)
        return false;

    uint16 slot = 0;
    for (; slot < MAX_QUEST_LOG_SIZE; ++slot)
        if (bot->GetQuestSlotQuestId(slot) == questId)
            break;
    if (slot == MAX_QUEST_LOG_SIZE)
        return false;
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);

    if (quest)
    {
        if (quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_TIMED))
            bot->RemoveTimedQuest(questId);

        if (quest->HasFlag(QUEST_FLAGS_FLAGS_PVP))
        {
            bot->pvpInfo.IsHostile = bot->pvpInfo.IsInHostileArea || bot->HasPvPForcingQuest();
            bot->UpdatePvPState();
        }
    }

    QuestBacklog::Clear(bot, questId);
    BotDestroyQuestItems(bot, questId);
    bot->RemoveActiveQuest(questId);
    bot->RemoveTimedAchievement(ACHIEVEMENT_TIMED_TYPE_QUEST, questId);

    // PORT: LoA tells scripts about the status change here (ScriptMgr::OnQuestStatusChange); SkyFire has no such
    // hook and its own abandon handler (HandleQuestLogRemoveQuest) notifies nothing, so there is nothing to call.

    bot->SetQuestSlot(slot, 0);
    bot->UpdateAchievementCriteria(ACHIEVEMENT_CRITERIA_TYPE_QUEST_ABANDONED, 1);

    botAI->GetRpgStatistic().questDropped++;
    QuestRetryPolicy::OnQuestEvent(botAI->GetQuestRetries(), questId, QuestRetryPolicy::QuestEvent::Dropped);
    if (BugSquad::Enabled()) BugSquadChecks::OnQuestFinished(bot, questId);
    return true;
}

namespace QuestEnderIndex
{
bool SpawnNear(uint32 questId, uint32 map, float x, float y, float yards);
}

bool NewRpgBaseAction::QuestEnderInSight(uint32 questId)
{
    float const range = QuestEnderGonePolicy::ENDER_SIGHT_YARDS;
    bool anyEnder = false;
    for (auto b = sObjectMgr->GetCreatureQuestInvolvedRelationReverseBounds(questId); b.first != b.second; ++b.first)
    {
        anyEnder = true;
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, b.first->second, range);
        for (Creature* creature : found)
            if (creature && creature->IsInWorld() && bot->CanSeeOrDetect(creature, true))
                return true;
    }
    for (auto b = sObjectMgr->GetGOQuestInvolvedRelationReverseBounds(questId); b.first != b.second; ++b.first)
    {
        anyEnder = true;
        std::list<GameObject*> found;
        bot->GetGameObjectListWithEntryInGrid(found, b.first->second, range);
        for (GameObject* object : found)
            if (object && object->IsInWorld() && bot->CanSeeOrDetect(object, true))
                return true;
    }
    // A quest with no ender in the data is handed in some other way: never count it as gone.
    return !anyEnder;
}

bool NewRpgBaseAction::NoteHandInPointVisit(uint32 questId, WorldPosition const& point)
{
    if (!sPlayerbotAIConfig->questAbandonGoneEnderEnable || point == WorldPosition() || point.GetMapId() != bot->GetMapId())
        return false;
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (!quest)
        return false;
    bool const complete = bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE;
    float const yards = bot->GetExactDist2d(point.GetPositionX(), point.GetPositionY());
    // Review of build 81: the hand-in point is a random point of the completion area, so the visit says something only
    // when the data puts an ender spawn (any phase) right here; an ender standing elsewhere in a big area, or on a
    // patrol, is no reason. Read only for a bot at the point (the index is built once).
    bool const spawnHere =
        complete && yards <= QuestEnderGonePolicy::AT_POINT_YARDS &&
        QuestEnderIndex::SpawnNear(questId, bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
                                   QuestEnderGonePolicy::SPAWN_NEAR_YARDS);
    if (!QuestEnderGonePolicy::EmptyVisit(complete, yards, spawnHere, spawnHere && QuestEnderInSight(questId)))
        return false;
    QuestRetryPolicy::Failure& failure = botAI->GetQuestRetries()[questId];
    bool const exempt = QuestEnderGonePolicy::Exempt(quest->GetRequiredClasses(), quest->GetRequiredSkill());
    bool const abandon = QuestEnderGonePolicy::NoteEmptyVisit(failure.noEnderVisits, exempt);
    uint32 const visits = failure.noEnderVisits;
    SF_LOG_INFO("playerbots", "[QUEST] %s stands at the hand-in point of %u %s and sees no ender (visit %u of %u%s) map=%u pos=(%.1f,%.1f,%.1f)",
                bot->GetName().c_str(), questId, quest->GetTitle().c_str(), visits, QuestEnderGonePolicy::VISITS_TO_ABANDON,
                exempt ? ", class or profession quest: kept" : "", bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
                bot->GetPositionZ());
    if (!abandon || !DropQuest(questId, true))
        return false;
    // Review of build 81: the entry stays and holds the quest for GONE_HOLD_MS, so a giver still in sight is not asked for
    // it again at once (accept, complete, three visits, abandon, forever).
    failure.noEnderVisits = 0;
    failure.goneAtMs = QuestEnderGonePolicy::GoneStamp(getMSTime());
    botAI->GetRpgStatistic().questAbandoned++;
    SF_LOG_INFO("playerbots", "[QUEST] %s abandons completed quest %u %s: no ender in sight at its hand-in point on %u visits, not taken again for %u hours",
                bot->GetName().c_str(), questId, quest->GetTitle().c_str(), visits,
                QuestEnderGonePolicy::GONE_HOLD_MS / (60 * 60 * 1000));
    if (BugSquad::Enabled())
        BugSquadChecks::OnMissingEnder(bot, questId, visits);
    return true;
}

bool NewRpgBaseAction::QuestRetryWaiting(uint32 questId)
{
    auto const& book = botAI->GetQuestRetries();
    auto const it = book.find(questId);
    uint32 const now = getMSTime();
    return it != book.end() && (QuestRetryPolicy::Wait(it->second, now, bot->GetZoneId(), bot->getLevel()) ||
                                QuestEnderGonePolicy::Gone(it->second.goneAtMs, now));
}

bool NewRpgBaseAction::QuestWorkInReach()
{
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 const questId = bot->GetQuestSlotQuestId(slot);
        if (!questId || QuestRetryWaiting(questId))
            continue;
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        // A grey quest is no reason to put a far hand-in off: the pick takes it only when nothing else is left.
        if (!quest || BotQuestIsLowLevel(bot, quest))
            continue;
        std::vector<POIInfo> poiInfo;
        if (GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
            return true;
    }
    return false;
}

bool NewRpgBaseAction::OrganizeQuestLog()
{
    int32 freeSlotNum = 0;
    for (uint16 i = 0; i < MAX_QUEST_LOG_SIZE; ++i)
        if (!bot->GetQuestSlotQuestId(i))
            freeSlotNum++;

    // it's ok if we have two more free slots
    if (freeSlotNum >= 2)
        return false;

    int32 dropped = 0;

    // Quests that are not worth doing, not capable of doing, or already failed.
    for (uint16 i = 0; i < MAX_QUEST_LOG_SIZE; ++i)
    {
        uint32 questId = bot->GetQuestSlotQuestId(i);
        if (!questId)
            continue;

        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest)
            continue;

        if (!IsQuestWorthDoing(quest) || !IsQuestCapableDoing(quest) ||
            bot->GetQuestStatus(questId) == QUEST_STATUS_FAILED)
        {
            if (DropQuest(questId))
                dropped++;
        }
    }

    // drop at most 8 quests at once to avoid repeated accept and drop
    if (dropped >= 8)
        return true;

    // Festival/class quests and quests belonging to another zone.
    for (uint16 i = 0; i < MAX_QUEST_LOG_SIZE; ++i)
    {
        uint32 questId = bot->GetQuestSlotQuestId(i);
        if (!questId)
            continue;

        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest)
            continue;

        int32 const zoneOrSort = quest->GetZoneOrSort();
        if (zoneOrSort < 0 || (zoneOrSort > 0 && uint32(zoneOrSort) != bot->GetZoneId()))
        {
            if (DropQuest(questId))
                dropped++;
        }
    }

    if (dropped >= 8)
        return true;

    // Still full: clear incomplete quests, keeping completed quests for turn-in.
    for (uint16 i = 0; i < MAX_QUEST_LOG_SIZE; ++i)
    {
        uint32 questId = bot->GetQuestSlotQuestId(i);
        if (!questId)
            continue;

        DropQuest(questId);
    }

    return true;
}

void NewRpgBaseAction::LogGiverSkipped(BotGuid giver, char const* why)
{
    WorldObject* object = ObjectAccessor::GetWorldObject(*bot, giver);
    SF_LOG_INFO("playerbots", "[QUEST] %s leaves quest giver %s (%u) alone for %u min: %s, %.0f yd away map=%u pos=(%.1f,%.1f,%.1f)",
                bot->GetName().c_str(), object ? object->GetName().c_str() : "?", giver.GetEntry(),
                QuestGiverDetourPolicy::BLOCK_MS / 60000, why, object ? bot->GetExactDist(object) : -1.0f, bot->GetMapId(),
                bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    if (BugSquad::Enabled() && giver.IsCreature())
        BugSquadChecks::OnGiver(bot, giver.GetEntry(), object, why, object ? bot->GetExactDist(object) : -1.0f);
}

bool NewRpgBaseAction::SearchQuestGiverAndAcceptOrReward()
{
    OrganizeQuestLog();

    if (BotGuid npcOrGo = ChooseNpcOrGameObjectToInteract(true, 80.0f, botAI->GetHandInTrip().active))
    {
        // BT-790: a giver the detour has walked to or talked to without a result is left alone for a while, so the
        // trip's own walk runs instead of the detour taking every tick.
        NewRpgInfo& info = botAI->GetRpgInfo();
        uint64 const giverKey = npcOrGo.GetRawValue();
        uint32 const clock = botAI->GetQuestClockMs();
        if (QuestGiverDetourPolicy::IsBlocked(info.giverDetour, giverKey, clock))
            return false;
        if (QuestGiverDetourPolicy::OnPick(info.giverDetour, giverKey, clock))
        {
            LogGiverSkipped(npcOrGo, "walk did not arrive");
            return false;
        }
        // BT-833: the count belongs to one status (one trip); it ran from the bot's login before, so a give-up line
        // could not tell a trip eaten by the detour from a bot that had detoured for hours.
        if (info.giverDetourSerial != info.serial)
        {
            info.giverDetourSerial = info.serial;
            info.giverDetourTicks = 0;
        }
        QuestHandInPolicy::Trip const& trip = botAI->GetHandInTrip();
        bool const isTripEnder = trip.active && trip.ender.entry == npcOrGo.GetEntry() &&
                                 trip.ender.gameObject == npcOrGo.IsGameObject();
        if (!QuestGiverDetourPolicy::TripAllowsDetour(trip.active, info.giverDetourTicks, isTripEnder))
            return false;
        ++info.giverDetourTicks;

        WorldObject* object = ObjectAccessor::GetWorldObject(*bot, npcOrGo);

        // issue #61: .botscenario wander/free-mode target trace. BotScenario::LogTarget de-dupes
        // kind=qg on the target's guid itself, so staying at the same quest giver across several
        // ticks logs it once, not on every Execute().
        if (object)
            BotScenario::LogTarget(bot, "qg", object, object->GetPositionX(), object->GetPositionY(), object->GetPositionZ());

        if (object && bot->CanInteractWithQuestGiver(object))
        {
            bool progressed = false;
            InteractWithNpcOrGameObjectForQuest(npcOrGo, &progressed);
            ForceToWait(5000);
            if (QuestGiverDetourPolicy::OnVisit(info.giverDetour, giverKey, clock, progressed))
                LogGiverSkipped(npcOrGo, "visits took and handed in nothing");
            return true;
        }

        return MoveWorldObjectTo(npcOrGo);
    }

    return false;
}

BotGuid NewRpgBaseAction::ChooseNpcOrGameObjectToInteract(bool questgiverOnly, float distanceLimit, bool tripDetour)
{
    // BT-940: in a hub the nearest giver was picked every tick even when the detour had given up on it or the trip's
    // budget was spent, so the trip's own ender beyond it was never visited.
    NewRpgInfo const& rpgInfo = botAI->GetRpgInfo();
    QuestHandInPolicy::Trip const& trip = botAI->GetHandInTrip();
    uint32 const detourClock = tripDetour ? botAI->GetQuestClockMs() : 0;
    uint32 const tripTicks = rpgInfo.giverDetourSerial == rpgInfo.serial ? rpgInfo.giverDetourTicks : 0;
    auto detourSkips = [&](WorldObject const* object)
    {
        if (!tripDetour)
            return false;
        BotGuid const guid(object->GetGUID());
        if (QuestGiverDetourPolicy::IsBlocked(rpgInfo.giverDetour, guid.GetRawValue(), detourClock))
            return true;
        bool const isEnder = trip.ender.entry == guid.GetEntry() && trip.ender.gameObject == guid.IsGameObject();
        return !QuestGiverDetourPolicy::TripAllowsDetour(true, tripTicks, isEnder);
    };

    GuidVector possibleTargets = AI_VALUE(GuidVector, "possible new rpg targets");
    GuidVector possibleGameObjects = AI_VALUE(GuidVector, "possible new rpg game objects");

    if (possibleTargets.empty() && possibleGameObjects.empty())
        return BotGuid::Empty;

    WorldObject* nearestObject = nullptr;

    // taxi-quest-stage-design.md B.3 item 3: a .botscenario quest stage started with "pick=nearest"
    // scans the whole list instead of stopping at the first quest giver in list order, so the bot
    // takes the true nearest one - the harness's deterministic stand-in for AC's random giver-visit
    // order (AC ChooseNpcOrGameObjectToInteract, NewRpgBaseAction.cpp:779/797, has the same `break`).
    bool const pickNearest = BotScenario::PickNearest(bot);

    auto considerAll = [&](GuidVector const& guids)
    {
        for (BotGuid const& guid : guids)
        {
            WorldObject* object = ObjectAccessor::GetWorldObject(*bot, guid);

            if (!object || !object->IsInWorld())
                continue;

            if (distanceLimit && bot->GetDistance(object) > distanceLimit)
                continue;

            if (detourSkips(object))
                continue;

            if (CanInteractWithQuestGiver(object) && HasQuestToAcceptOrReward(object))
            {
                if (!nearestObject || bot->GetExactDist(nearestObject) > bot->GetExactDist(object))
                    nearestObject = object;
                if (!pickNearest)
                    break;
            }
        }
    };

    considerAll(possibleTargets);
    considerAll(possibleGameObjects);

    if (nearestObject)
        return nearestObject->GetGUID();

    // No quest giver with anything to offer.
    if (questgiverOnly)
        return BotGuid::Empty;

    if (possibleTargets.empty())
        return BotGuid::Empty;

    // HARNESS-SPEC-botscenario-v2 G3.3: deterministic pick for this non-quest-giver random branch -
    // take the nearest candidate instead of a random one. possibleTargets isn't distance-sorted, so
    // this is a plain min-distance scan.
    if (BotScenario::PickNearest(bot))
    {
        WorldObject* nearest = nullptr;
        for (BotGuid const& guid : possibleTargets)
        {
            WorldObject* candidate = ObjectAccessor::GetCreatureOrPetOrVehicle(*bot, guid);
            if (!candidate)
                candidate = ObjectAccessor::GetGameObject(*bot, guid);

            if (!candidate || !candidate->IsInWorld())
                continue;

            if (!nearest || bot->GetExactDist(candidate) < bot->GetExactDist(nearest))
                nearest = candidate;
        }

        return nearest ? BotGuid(nearest->GetGUID()) : BotGuid::Empty;
    }

    BotGuid guid = possibleTargets[urand(0, possibleTargets.size() - 1)];
    WorldObject* object = ObjectAccessor::GetCreatureOrPetOrVehicle(*bot, guid);
    if (!object)
        object = ObjectAccessor::GetGameObject(*bot, guid);

    if (object && object->IsInWorld())
        return object->GetGUID();

    return BotGuid::Empty;
}

bool NewRpgBaseAction::HasQuestToAcceptOrReward(WorldObject* object)
{
    if (!object)
        return false;

    BotGuid guid = object->GetGUID();
    bot->PrepareQuestMenu(guid);

    QuestMenu const& menu = bot->PlayerTalkClass->GetQuestMenu();
    if (menu.Empty())
        return false;

    bool const debugBot = !sPlayerbotAIConfig->debugBotNames.empty() && sPlayerbotAIConfig->debugBotNames.count(bot->GetName());
    if (debugBot)
        SF_LOG_DEBUG("playerbots", "[QUEST] %s giver=%s menu=%u", bot->GetName().c_str(), object->GetName().c_str(),
                     menu.GetMenuItemCount());

    // Rewards first: handing in is always preferable to taking another quest.
    for (uint32 idx = 0; idx < menu.GetMenuItemCount(); ++idx)
    {
        QuestMenuItem const& item = menu.GetItem(idx);
        Quest const* quest = sObjectMgr->GetQuestTemplate(item.QuestId);
        if (!quest)
            continue;

        if (bot->GetQuestStatus(item.QuestId) == QUEST_STATUS_COMPLETE && CanRewardQuestAC(bot, quest))
            return true;
    }

    for (uint32 idx = 0; idx < menu.GetMenuItemCount(); ++idx)
    {
        QuestMenuItem const& item = menu.GetItem(idx);
        Quest const* quest = sObjectMgr->GetQuestTemplate(item.QuestId);
        if (!quest)
            continue;

        // #72 perf: the #62 [QUEST] diagnostic below used to evaluate all four checks for every menu entry of every
        // nearby quest giver, for every bot, before the status test - CanTakeQuest/CanAddQuest walk the quest's
        // conditions, prerequisites, skill and bag space even for quests the bot already has or has done. AC
        // (Ai/World/Rpg/Action/NewRpgBaseAction.cpp:883-884) short-circuits on QUEST_STATUS_NONE first; so does this
        // now, and the four values are only computed for the watched DebugBotNames bots.
        if (debugBot)
            SF_LOG_DEBUG("playerbots", "[QUEST] %s quest=%u status=%d take=%d add=%d worth=%d capable=%d",
                         bot->GetName().c_str(), item.QuestId, int(bot->GetQuestStatus(item.QuestId)),
                         bot->CanTakeQuest(quest, false) ? 1 : 0, bot->CanAddQuest(quest, false) ? 1 : 0,
                         IsQuestWorthDoing(quest) ? 1 : 0, IsQuestCapableDoing(quest) ? 1 : 0);

        if (bot->GetQuestStatus(item.QuestId) == QUEST_STATUS_NONE && !QuestRetryWaiting(item.QuestId) && bot->CanTakeQuest(quest, false) &&
            bot->CanAddQuest(quest, false) && IsQuestWorthDoing(quest) && IsQuestCapableDoing(quest))
            return true;
    }

    return false;
}

namespace
{
    /// Random convex weights, so repeated calls spread bots over a POI area instead of stacking
    /// them all on its centroid.
    std::vector<float> GenerateRandomWeights(size_t n)
    {
        std::vector<float> weights(n);
        float sum = 0.0f;

        for (size_t i = 0; i < n; ++i)
        {
            weights[i] = float(rand_norm());
            sum += weights[i];
        }

        if (sum <= 0.0f)
            return std::vector<float>(n, 1.0f / float(n));

        for (size_t i = 0; i < n; ++i)
            weights[i] /= sum;

        return weights;
    }
}

bool NewRpgBaseAction::GetQuestPOIPosAndObjectiveIdx(uint32 questId, std::vector<POIInfo>& poiInfo, bool toComplete)
{
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (!quest)
        return false;

    QuestPOIVector const* poiData = sObjectMgr->GetQuestPOIVector(questId);
    if (!poiData)
        return false;

    QuestStatus const status = bot->GetQuestStatus(questId);

    // Turn the blob's points into one position, and reject it if it is far away, off this zone,
    // or has no usable height.
    auto blobPosition = [this](QuestPOI const& blob, float& dx, float& dy) -> bool
    {
        if (blob.MapId != bot->GetMapId() || blob.points.empty())
            return false;

        dx = 0.f;
        dy = 0.f;

        // issue #105: quest_poi_points can carry the INT32_MIN sentinel for a point that must not be
        // used (quest 24589 "Lord Jaraxxus Must Die!" has one). Averaging it in produces a position
        // outside the world, and any grid lookup on that position used to crash the worldserver.
        constexpr float worldLimit = 17066.0f;
        uint32 usedPoints = 0;

        // taxi-quest-stage-design.md B.3 item 3: a .botscenario quest stage started with
        // "pick=nearest" uses equal weights - the blob centroid - instead of a random convex
        // combination, so the harness POI point is deterministic (AC GetQuestPOIPosAndObjectiveIdx,
        // NewRpgBaseAction.cpp:929/1001, has the same random draw otherwise).
        std::vector<float> weights = BotScenario::PickNearest(bot)
            ? std::vector<float>(blob.points.size(), 1.0f / float(blob.points.size()))
            : GenerateRandomWeights(blob.points.size());
        for (size_t i = 0; i < blob.points.size(); ++i)
        {
            float const px = float(blob.points[i].x);
            float const py = float(blob.points[i].y);
            if (std::fabs(px) > worldLimit || std::fabs(py) > worldLimit)
                continue;

            dx += px * weights[i];
            dy += py * weights[i];
            ++usedPoints;
        }

        if (!usedPoints)
            return false;

        if (bot->GetDistance2d(dx, dy) >= 1500.0f)
            return false;

        // BT-926: no POI under the world where the terrain read finds nothing (QuestPoiHeight.h).
        float dz = 0.f;
        if (!QuestPoiHeight::Surface(bot->GetMap()->GetHeight(bot->GetPhaseMask(), dx, dy, MAX_HEIGHT),
                                     bot->GetMap()->GetWaterLevel(dx, dy), dz))
            return false;

        if (bot->GetZoneId() != bot->GetMap()->GetZoneId(dx, dy, dz))
            return false;

        return true;
    };

    if (toComplete && status == QUEST_STATUS_COMPLETE)
    {
        for (QuestPOI const& blob : *poiData)
        {
            // ObjectiveIndex -1 marks the hand-in location.
            if (blob.ObjectiveIndex != -1)
                continue;

            float dx = 0.f, dy = 0.f;
            if (!blobPosition(blob, dx, dy))
                continue;

            poiInfo.push_back({{dx, dy}, blob.ObjectiveIndex});
        }

        return !poiInfo.empty();
    }

    if (status != QUEST_STATUS_INCOMPLETE)
        return false;

    // MoP tracks progress per QuestObjective rather than through the 3.3.5 RequiredNpcOrGo /
    // RequiredItem arrays; the POI entries key off the objective's index (LegacyPoiIndex).
    std::vector<int32> incompleteObjectiveIdx;
    for (QuestObjective const& objective : BotQuestObjectives(quest))
    {
        if (!BotIsQuestObjectiveComplete(bot, quest, objective))
            incompleteObjectiveIdx.push_back(LegacyPoiIndex(objective));
    }

    if (incompleteObjectiveIdx.empty())
        return false;

    for (QuestPOI const& blob : *poiData)
    {
        if (std::find(incompleteObjectiveIdx.begin(), incompleteObjectiveIdx.end(), blob.ObjectiveIndex) ==
            incompleteObjectiveIdx.end())
            continue;

        float dx = 0.f, dy = 0.f;
        if (!blobPosition(blob, dx, dy))
            continue;

        poiInfo.push_back({{dx, dy}, blob.ObjectiveIndex});
    }

    return !poiInfo.empty();
}

bool NewRpgBaseAction::SelectRandomFlightTaxiNode(uint32& flightMasterEntry, WorldPosition& flightMasterPos,
                                                  std::vector<uint32>& path)
{
    TravelMgr::FlightMasterInfo const* info = sTravelMgr.GetNearestFlightMasterInfo(bot);
    if (!info)
        return false;

    std::vector<std::vector<uint32>> availablePaths = sTravelMgr.GetOptimalFlightDestinations(bot);
    if (availablePaths.empty())
        return false;

    flightMasterEntry = info->templateEntry;
    flightMasterPos = info->pos;
    path = availablePaths[urand(0, availablePaths.size() - 1)];

    SF_LOG_DEBUG("playerbots", "[New RPG] Bot %s select random flight taxi node from:%u (node %u) to:%u (%u available)",
                 bot->GetName().c_str(), flightMasterEntry, path.front(), path.back(), uint32(availablePaths.size()));
    return true;
}

WorldPosition NewRpgBaseAction::SelectRandomGrindPos(Player* bot)
{
    // issue #97 guard, kept: unreachable outside a battleground, and "new rpg" is never on in one.
    if (bot->InBattleground())
        return WorldPosition();

    // Test harness: a scenario with "grind=x,y,z" sends both cores to the same point.
    WorldPosition scenarioPoint;
    if (BotScenario::GrindPoint(bot, scenarioPoint))
        return scenarioPoint;

    // Owner decision 2026-12-09: no grind spot in a zone the bot just kept dying in (Manager/DeathGuard.h); grind spots
    // are picked in the bot's own zone, so it does other work (quests, travel) until the avoidance ends.
    if (DeathGuard::Avoided(bot, bot->GetZoneId()))
        return WorldPosition();

    std::vector<WorldLocation> const& locs = sTravelMgr.GetLocsPerLevelCache(bot->getLevel());
    float hiRange = 500.0f;
    float loRange = 2500.0f;
    if (bot->getLevel() < 5)
    {
        hiRange /= 3;
        loRange /= 3;
    }
    std::vector<WorldLocation> lo_prepared_locs, hi_prepared_locs;

    bool inCity = false;
    if (AreaTableEntry const* zone = GetAreaEntryByAreaID(bot->GetZoneId()))
    {
        if (zone->m_flags & AREA_FLAG_CAPITAL)
            inCity = true;
    }

    // BT-951: Map::GetZoneId and Map::IsInWater created the grid of every candidate, 50 to 200 ms per pick at 800 bots.
    // On a grid that is loaded anyway the exact lookups stay; on any other the terrain answers of the cache decide.
    std::vector<TravelMgr::LocTerrain> const& terrain = sTravelMgr.GetLocTerrainPerLevelCache(bot->getLevel());
    uint32 const botZone = bot->GetZoneId();
    Map* const map = bot->GetMap();
    for (size_t i = 0; i < locs.size(); ++i)
    {
        WorldLocation const& loc = locs[i];
        if (bot->GetMapId() != loc.GetMapId())
            continue;

        if (bot->GetExactDist(&loc) > 2500.0f)
            continue;

        float const x = loc.GetPositionX(), y = loc.GetPositionY(), z = loc.GetPositionZ();
        bool const exact = i >= terrain.size() || map->IsGridLoaded(x, y);
        if (!inCity && (exact ? map->GetZoneId(x, y, z) : terrain[i].zoneId) != botZone)
            continue;

        // #707 (Cataclysm sea-floor camps, the Tanaris sunken ships): AC's RandomTeleportByLocations filter
        // (Bot/RandomPlayerbotMgr.cpp:1692 `if (map->IsInWater(...)) continue;`).
        if (exact ? map->IsInWater(x, y, z) : terrain[i].inWater)
            continue;

        if (bot->GetExactDist(&loc) < hiRange)
            hi_prepared_locs.push_back(loc);

        if (bot->GetExactDist(&loc) < loRange)
            lo_prepared_locs.push_back(loc);
    }
    // HARNESS-SPEC-botscenario-v2 G3.1: deterministic pick - nearest of lo_prepared_locs, skipping
    // the 50/50 hi/lo roll.
    bool const pickNearest = BotScenario::PickNearest(bot);

    WorldPosition dest{};
    if (pickNearest)
    {
        for (WorldLocation const& loc : lo_prepared_locs)
            if (dest == WorldPosition() || bot->GetExactDist(&loc) < bot->GetExactDist(&dest))
                dest = loc;
    }
    else if (urand(1, 100) <= 50 && !hi_prepared_locs.empty())
        dest = hi_prepared_locs[SpreadCensus::PickLocation(bot, hi_prepared_locs, inCity)];
    else if (!lo_prepared_locs.empty())
        dest = lo_prepared_locs[SpreadCensus::PickLocation(bot, lo_prepared_locs, inCity)];

    SF_LOG_DEBUG("playerbots", "[New RPG] Bot %s select random grind pos Map:%u X:%f Y:%f Z:%f (%u+%u available in %u)",
                 bot->GetName().c_str(), dest.GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(),
                 uint32(hi_prepared_locs.size()), uint32(lo_prepared_locs.size() - hi_prepared_locs.size()),
                 uint32(locs.size()));
    return dest;
}

WorldPosition NewRpgBaseAction::SelectRandomCampPos(Player* bot)
{
    // AC parity (issue #61): AC NewRpgBaseAction.cpp:1051-1092. Camp destinations now come from
    // TravelMgr's innkeeper/flight-master hub cache instead of the RandomPlayerbotMgr city cache, so
    // the issue #86 "20% chance of a city on another continent" cross-map camp trip and the issue #96
    // enemy-capital guard (the faction filter on TravelMgr's hub build already excludes hostile NPCs)
    // are both dropped, matching AC exactly.
    if (bot->InBattleground())  // issue #97 guard, kept (see 4.8)
        return WorldPosition();

    // #218 (BEYOND AC, MoP only): RoamTransportCampChance percent of camp picks try a level-matched hub on another
    // continent the travel graph reaches (boat / zeppelin / portal). Never for a status a .botscenario pins or picks
    // deterministically, so the 1:1 scenario legs stay AC-identical.
    if (uint32 const pct = RoamTransport::CampChancePct())
    {
        if (!BotScenario::IsStatusLocked(bot) && !BotScenario::PickNearest(bot) && urand(1, 100) <= pct)
        {
            WorldPosition const farHub = RoamTransport::SelectCrossMapHub(bot);
            if (farHub != WorldPosition())
            {
                SF_LOG_DEBUG("playerbots", "[New RPG] Bot %s select cross-map camp pos Map:%u X:%f Y:%f Z:%f (from map %u)",
                             bot->GetName().c_str(), farHub.GetMapId(), farHub.GetPositionX(), farHub.GetPositionY(),
                             farHub.GetPositionZ(), bot->GetMapId());
                return farHub;
            }
        }
    }

    std::vector<WorldLocation> const& locs = sTravelMgr.GetTravelHubs(bot);

    bool inCity = false;
    if (AreaTableEntry const* zone = GetAreaEntryByAreaID(bot->GetZoneId()))
    {
        if (zone->m_flags & AREA_FLAG_CAPITAL)
            inCity = true;
    }

    std::vector<WorldLocation> prepared_locs;
    for (auto& loc : locs)
    {
        if (bot->GetMapId() != loc.GetMapId())
            continue;

        float range = bot->getLevel() <= 5 ? 500.0f : 2500.0f;
        if (bot->GetExactDist(&loc) > range)
            continue;

        if (bot->GetExactDist(&loc) < 50.0f)
            continue;

        // BT-951: no grid is created for a hub nobody stands near (TerrainZones.h).
        if (!inCity && sTerrainZones.ZoneIdAt(bot->GetMap(), loc.GetPositionX(), loc.GetPositionY(),
                                              loc.GetPositionZ()) != bot->GetZoneId())
            continue;

        prepared_locs.push_back(loc);
    }
    // HARNESS-SPEC-botscenario-v2 G3.2: deterministic pick - nearest valid hub, the same way as
    // SelectRandomGrindPos above.
    bool const pickNearest = BotScenario::PickNearest(bot);

    WorldPosition dest{};
    if (pickNearest)
    {
        for (WorldLocation const& loc : prepared_locs)
            if (dest == WorldPosition() || bot->GetExactDist(&loc) < bot->GetExactDist(&dest))
                dest = loc;
    }
    else if (!prepared_locs.empty())
        dest = prepared_locs[SpreadCensus::PickLocation(bot, prepared_locs, inCity)];

    SF_LOG_DEBUG("playerbots", "[New RPG] Bot %s select random inn keeper pos Map:%u X:%f Y:%f Z:%f (%u available in %u)",
                 bot->GetName().c_str(), dest.GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(),
                 uint32(prepared_locs.size()), uint32(locs.size()));
    return dest;
}

// =====================================================================================================================
// MoP/Cata extension, owner 2026-10-16, #843 (BEYOND AC): quest hub search.
// AC's quest flow (WotLK data) relies on each hub offering its level's quests at once. Cataclysm rebuilt the old zones
// as chains, so on this core a hub's givers often offer nothing until a chain starter elsewhere in the zone is done
// (Durotar: Razor Hill's Gar'Thok 25171/25173/25177 need 25168 from Sen'jin Village). AC's CheckRpgStatusAvailable then
// never finds DO_QUEST available and the bot falls back to WANDER_NPC (w71p: MoP DO_QUEST 32.8 % vs AC 46.3 %).
// AC's code path is kept: only when an IDLE bot has no doable quest in its log does DO_QUEST stay a candidate, and only
// if a quest giver in the bot's zone has a quest it can take now. Picking it sends the bot there with AC's GO_CAMP
// travel (MoveFarTo), and the quest is taken on arrival through AC's own accept path (SearchQuestGiverAndAcceptOrReward,
// GO_CAMP -> WANDER_NPC). Gate: AiPlayerbot.RpgQuestHubSearchEnable (0 = exactly AC). Runs only at the IDLE status
// pick (CheckRpgStatusAvailable + RandomChangeStatus, one search shared by both), never per tick.
// =====================================================================================================================
namespace QuestHubSearch
{
// BT-152: event hooks invalidate the small active-event snapshot, not the spawn index.
std::atomic<uint32> eventGeneration{0};
void OnGameEvent() { ++eventGeneration; }

// A creature quest-giver spawn on a continent, indexed once per map from the spawn store.
struct StarterSpawn
{
    uint32 entry;
    uint32 spawnId;
    uint32 phaseMask;
    float x;
    float y;
    float z;
    std::vector<int32> events;
};

struct Pick
{
    uint32 entry = 0;
    uint32 spawnId = 0;
    uint32 questId = 0;
    WorldPosition pos{};
    float dist = 0.0f;
    uint32 nextZone = 0;  // BT-232: the giver stands in this other zone (the next-zone pass), else 0
};

struct BotState
{
    bool hasPick = false;  // found by CheckRpgStatusAvailable, consumed by RandomChangeStatus in the same draw
    uint32 pickMs = 0;
    Pick pick;
    bool hasNone = false;  // the last search found nothing
    uint32 noneMs = 0;
    std::unordered_map<uint64, uint32> targeted;  // (spawnId << 32 | questId) -> getMSTime() of the trip
    bool onTrip = false;  // #872: set by MarkTargeted (hub pick -> GO_CAMP), cleared at the next IDLE draw or on accept
};

constexpr uint32 PICK_REUSE_MS = 2 * IN_MILLISECONDS;                  // check and draw run in the same Execute()
constexpr uint32 NONE_COOLDOWN_MS = 2 * MINUTE * IN_MILLISECONDS;      // no takeable quest here: AC behaviour meanwhile
constexpr uint32 RETARGET_COOLDOWN_MS = 30 * MINUTE * IN_MILLISECONDS; // never re-pick a giver/quest it just went to
constexpr size_t MAX_GIVERS_CHECKED = 24;                              // nearest spawns whose quests are evaluated
constexpr uint32 MAX_ZONE_LOOKUPS = 8;                                 // terrain zone lookups per search

std::once_flag indexOnce;
std::unordered_map<uint32, std::vector<StarterSpawn>> spawnsByMap;  // written once under indexOnce, then read-only
std::mutex stateLock;
std::unordered_map<BotGuid, BotState> states;

void BuildIndex()
{
    // BT-152: SkyFire stores positive and negative event spawn lists around the event count offset.
    // Collect them once so the active snapshot can filter both kinds without rebuilding the index.
    std::unordered_map<uint32, std::vector<int32>> eventSpawns;
    int32 const eventCount = int32(sGameEventMgr->GetEventMap().size());
    auto const& lists = sGameEventMgr->mGameEventCreatureGuids;
    for (size_t i = 0; i < lists.size(); ++i)
    {
        int32 const eventId = int32(i) - eventCount + 1;
        if (eventId)
            for (uint32 guid : lists[i])
                eventSpawns[guid].push_back(eventId);
    }

    uint32 total = 0;
    for (auto const& itr : sObjectMgr->GetAllCreatureData())
    {
        CreatureData const& data = itr.second;
        // Phase-id and phase-group spawns are not reliably visible to a roaming bot.
        if (!data.dbData || data.phaseid || data.phaseGroup)
            continue;

        MapEntry const* mapEntry = sMapStore.LookupEntry(data.mapid);
        if (!mapEntry || mapEntry->Instanceable())
            continue;

        CreatureTemplate const* tmpl = sObjectMgr->GetCreatureTemplate(data.id);
        if (!tmpl || !((tmpl->npcflag | data.npcflag) & UNIT_NPC_FLAG_QUESTGIVER))
            continue;

        // Spawns with a phase id or group were skipped above, so what is left is in the default phase.
        spawnsByMap[data.mapid].push_back({data.id, itr.first, PHASEMASK_NORMAL, data.posX, data.posY, data.posZ, eventSpawns[itr.first]});
        ++total;
    }

    SF_LOG_INFO("playerbots", "[New RPG] quest hub search index: %u quest-giver spawns on %u maps", total,
                uint32(spawnsByMap.size()));
}

bool Enabled(Player* bot)
{
    // Off in a deterministic .botscenario (pick=nearest) so those 1:1 legs stay AC-identical (#218 precedent).
    return sPlayerbotAIConfig->rpgQuestHubSearchEnable && sPlayerbotAIConfig->rpgQuestHubSearchRadius > 0.0f &&
           !BotScenario::PickNearest(bot) && bot->GetMap() && !bot->GetMap()->Instanceable();
}

// BT-152: refresh after the core hook, never rebuild the spawn index per event or per tick. Also read by the BT-210
// quest ender index.
GameEventMgr::ActiveEvents ActiveEventsSnapshot()
{
    static std::mutex eventLock;
    static GameEventMgr::ActiveEvents activeEvents;
    static uint32 seenGeneration = 0;
    static bool initialized = false;
    std::lock_guard<std::mutex> guard(eventLock);
    uint32 const generation = eventGeneration.load();
    if (!initialized || generation != seenGeneration)
    {
        activeEvents = sGameEventMgr->GetActiveEventList();
        seenGeneration = generation;
        initialized = true;
    }
    return activeEvents;
}

// A spawn listed for a game event shows only while that event runs; a negative listing hides it meanwhile.
bool EventSpawnShown(std::vector<int32> const& events, GameEventMgr::ActiveEvents const& active)
{
    bool positive = false, positiveActive = false, negativeActive = false;
    for (int32 id : events)
    {
        if (id > 0)
        {
            positive = true;
            positiveActive |= active.count(uint16(id)) != 0;
        }
        else
            negativeActive |= active.count(uint16(-id)) != 0;
    }
    return !((positive && !positiveActive) || negativeActive);
}

// canTake(Quest const*): the bot can take this quest now - the same test HasQuestToAcceptOrReward applies at the giver.
template <class CanTake>
bool Search(Player* bot, std::unordered_map<uint64, uint32> const& targeted, CanTake const& canTake, Pick& out,
            bool sameZoneOnly = true)
{
    std::call_once(indexOnce, BuildIndex);

    GameEventMgr::ActiveEvents const snapshot = ActiveEventsSnapshot();
    auto mapItr = spawnsByMap.find(bot->GetMapId());
    if (mapItr == spawnsByMap.end())
        return false;

    // BT-232: the next-zone pass looks farther and through more givers (QuestLevelingPolicy.h).
    float const radius = sPlayerbotAIConfig->rpgQuestHubSearchRadius *
                         (sameZoneOnly ? 1.0f : QuestLevelingPolicy::NEXT_ZONE_RADIUS_FACTOR);
    float const radiusSq = radius * radius;
    uint32 const botPhase = bot->GetPhaseMask();

    std::vector<std::pair<float, StarterSpawn const*>> nearby;
    for (StarterSpawn const& spawn : mapItr->second)
    {
        if (!(spawn.phaseMask & botPhase))
            continue;
        if (!EventSpawnShown(spawn.events, snapshot))
            continue;

        float const dx = spawn.x - bot->GetPositionX();
        float const dy = spawn.y - bot->GetPositionY();
        float const distSq = dx * dx + dy * dy;
        if (distSq > radiusSq)
            continue;

        nearby.emplace_back(distSq, &spawn);
    }

    size_t const count =
        std::min(nearby.size(), sameZoneOnly ? MAX_GIVERS_CHECKED : QuestLevelingPolicy::NEXT_ZONE_GIVERS_CHECKED);
    std::partial_sort(nearby.begin(), nearby.begin() + count, nearby.end(),
                      [](std::pair<float, StarterSpawn const*> const& a, std::pair<float, StarterSpawn const*> const& b)
                      { return a.first < b.first; });

    FactionTemplateEntry const* botFaction = bot->GetFactionTemplateEntry();
    uint32 const botZone = bot->GetZoneId();
    uint32 zoneLookups = 0;

    for (size_t i = 0; i < count; ++i)
    {
        StarterSpawn const& spawn = *nearby[i].second;

        if (botFaction)
        {
            CreatureTemplate const* tmpl = sObjectMgr->GetCreatureTemplate(spawn.entry);
            FactionTemplateEntry const* giverFaction = tmpl ? sFactionTemplateStore.LookupEntry(tmpl->faction_A) : nullptr;
            if (giverFaction && giverFaction->IsHostileTo(*botFaction))
                continue;
        }

        uint32 questId = 0;
        QuestRelationBounds const relations = sObjectMgr->GetCreatureQuestRelationBounds(spawn.entry);
        for (QuestRelations::const_iterator relation = relations.first; relation != relations.second; ++relation)
        {
            uint32 const relQuestId = relation->second;
            if (targeted.count((uint64(spawn.spawnId) << 32) | relQuestId))
                continue;

            Quest const* quest = sObjectMgr->GetQuestTemplate(relQuestId);
            if (quest && canTake(quest))
            {
                questId = relQuestId;
                break;
            }
        }

        if (!questId)
            continue;

        // Same zone only, like AC's GO_CAMP pick (SelectRandomCampPos). BT-232: the next-zone pass takes the nearest
        // giver of an at-level quest in any zone, once the bot's own zone has none.
        if (sameZoneOnly)
        {
            if (++zoneLookups > MAX_ZONE_LOOKUPS)
                break;
            if (sTerrainZones.ZoneIdAt(bot->GetMap(), spawn.x, spawn.y, spawn.z) != botZone)
                continue;
        }

        out.entry = spawn.entry;
        out.spawnId = spawn.spawnId;
        out.questId = questId;
        out.pos = WorldPosition(bot->GetMapId(), spawn.x, spawn.y, spawn.z);
        out.dist = std::sqrt(nearby[i].first);
        return true;
    }

    return false;
}

template <class CanTake>
bool Find(Player* bot, CanTake const& canTake, Pick& out)
{
    std::unordered_map<uint64, uint32> targeted;
    {
        std::lock_guard<std::mutex> guard(stateLock);
        BotState& state = states[bot->GetGUID()];

        if (state.hasPick && GetMSTimeDiffToNow(state.pickMs) < PICK_REUSE_MS)
        {
            out = state.pick;
            return true;
        }
        state.hasPick = false;

        if (state.hasNone && GetMSTimeDiffToNow(state.noneMs) < NONE_COOLDOWN_MS)
            return false;

        for (auto it = state.targeted.begin(); it != state.targeted.end();)
        {
            if (GetMSTimeDiffToNow(it->second) >= RETARGET_COOLDOWN_MS)
                it = state.targeted.erase(it);
            else
                ++it;
        }
        targeted = state.targeted;
    }

    // The search runs outside the lock: it reads only the bot (this thread) and load-time data.
    bool found = Search(bot, targeted, canTake, out);
    // BT-232 (owner 2026-11-16: move on to the next zone when the quests run out): nothing to take in this zone, so look
    // for the nearest giver of an at-level quest beyond it and walk there (GO_CAMP, as the zone pick).
    if (!found && Search(bot, targeted, canTake, out, false))
    {
        found = true;
        uint32 const zone = sTerrainZones.ZoneIdAt(bot->GetMap(), out.pos.GetPositionX(), out.pos.GetPositionY(),
                                                   out.pos.GetPositionZ());
        if (zone != bot->GetZoneId())
            out.nextZone = zone;
    }

    std::lock_guard<std::mutex> guard(stateLock);
    BotState& state = states[bot->GetGUID()];
    if (found)
    {
        state.hasPick = true;
        state.pickMs = getMSTime();
        state.pick = out;
        state.hasNone = false;
    }
    else
    {
        state.hasNone = true;
        state.noneMs = getMSTime();
        SF_LOG_DEBUG("playerbots", "[New RPG] %s quest hub search -> none (map %u zone %u level %u)",
                     bot->GetName().c_str(), bot->GetMapId(), bot->GetZoneId(), uint32(bot->getLevel()));
    }
    return found;
}

void MarkTargeted(Player* bot, Pick const& pick)
{
    std::lock_guard<std::mutex> guard(stateLock);
    BotState& state = states[bot->GetGUID()];
    state.targeted[(uint64(pick.spawnId) << 32) | pick.questId] = getMSTime();
    state.hasPick = false;
    state.onTrip = true;  // #872
}

// #872: any new IDLE draw ends a trip, so the flag never outlives the GO_CAMP -> WANDER_NPC the hub pick started.
void ClearTrip(Player* bot)
{
    std::lock_guard<std::mutex> guard(stateLock);
    auto itr = states.find(bot->GetGUID());
    if (itr != states.end())
        itr->second.onTrip = false;
}

// #872: true (and the trip ends) when the bot is on a hub trip.
bool TakeTrip(Player* bot)
{
    std::lock_guard<std::mutex> guard(stateLock);
    auto itr = states.find(bot->GetGUID());
    if (itr == states.end() || !itr->second.onTrip)
        return false;
    itr->second.onTrip = false;
    return true;
}
}  // namespace QuestHubSearch
// ============================== end MoP/Cata extension #843 (quest hub search) ==============================

// BT-210: completed quests whose ender is far away or in another zone. The DO_QUEST pick only knows a hand-in POI in
// the bot's zone within 1,500 yd and the opportunistic turn-in looks 80 yd around, so 24 of 27 bots on "Ride to
// Ironforge" (16 of 24 on "Continue to Stormwind", 20 of 23 on "Report to Ironforge") kept the quest complete in the
// log. The trip goes to the ender's real spawn; decisions are in Utils/QuestHandInPolicy.h.
namespace QuestEnderIndex
{
struct EnderSpawn
{
    QuestHandInPolicy::Spawn spawn;
    std::vector<int32> events;
};

std::once_flag indexOnce;
// Written once under indexOnce, then read-only: quest ender entry -> its open-world, default-phase spawns.
std::unordered_map<uint32, std::vector<EnderSpawn>> creatureSpawns;
std::unordered_map<uint32, std::vector<EnderSpawn>> gameObjectSpawns;
// BT-931 review: every spawn of a quest ender entry, any phase, any map (where it stands in the data, seen or not).
struct SpawnPoint
{
    uint32 map;
    float x;
    float y;
};
std::unordered_map<uint32, std::vector<SpawnPoint>> creatureSpawnsAnyPhase;
std::unordered_map<uint32, std::vector<SpawnPoint>> gameObjectSpawnsAnyPhase;

using RpgSpawnIndex::EventSpawns;
using RpgSpawnIndex::OpenWorld;

void Build()
{
    auto const creatureEvents = EventSpawns(sGameEventMgr->mGameEventCreatureGuids);
    auto const gameObjectEvents = EventSpawns(sGameEventMgr->mGameEventGameobjectGuids);
    uint32 total = 0;

    for (auto const& itr : sObjectMgr->GetAllCreatureData())
    {
        CreatureData const& data = itr.second;
        if (!data.dbData)
            continue;
        QuestRelationBounds const enders = sObjectMgr->GetCreatureQuestInvolvedRelationBounds(data.id);
        if (enders.first == enders.second)
            continue;
        creatureSpawnsAnyPhase[data.id].push_back({data.mapid, data.posX, data.posY});
        // Phase-id and phase-group spawns are not reliably visible to a roaming bot (as the quest hub search).
        if (data.phaseid || data.phaseGroup || !OpenWorld(data.mapid))
            continue;
        EnderSpawn ender;
        ender.spawn = {itr.first, data.id, false, data.mapid, data.posX, data.posY, data.posZ};
        auto const events = creatureEvents.find(itr.first);
        if (events != creatureEvents.end())
            ender.events = events->second;
        creatureSpawns[data.id].push_back(std::move(ender));
        ++total;
    }

    for (auto const& itr : sObjectMgr->GetAllGameObjectData())
    {
        GameObjectData const& data = itr.second;
        if (!data.dbData)
            continue;
        QuestRelationBounds const enders = sObjectMgr->GetGOQuestInvolvedRelationBounds(data.id);
        if (enders.first == enders.second)
            continue;
        gameObjectSpawnsAnyPhase[data.id].push_back({data.mapid, data.posX, data.posY});
        if (data.phaseid || data.phaseGroup || !OpenWorld(data.mapid))
            continue;
        EnderSpawn ender;
        ender.spawn = {itr.first, data.id, true, data.mapid, data.posX, data.posY, data.posZ};
        auto const events = gameObjectEvents.find(itr.first);
        if (events != gameObjectEvents.end())
            ender.events = events->second;
        gameObjectSpawns[data.id].push_back(std::move(ender));
        ++total;
    }

    SF_LOG_INFO("playerbots", "[New RPG] quest ender index: %u spawns of %u creatures and %u game objects", total,
                uint32(creatureSpawns.size()), uint32(gameObjectSpawns.size()));
}

bool FriendlyEnough(FactionTemplateEntry const* botFaction, uint32 enderFaction)
{
    if (!botFaction || !enderFaction)
        return true;
    FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(enderFaction);
    return !faction || !faction->IsHostileTo(*botFaction);
}

// Every spawn of this quest's enders the bot could hand in to: its map, a running event, a faction that talks to it.
std::vector<QuestHandInPolicy::Spawn> UsableSpawns(Player* bot, uint32 questId, GameEventMgr::ActiveEvents const& active,
                                                   bool anyMap = false)
{
    std::call_once(indexOnce, Build);
    std::vector<QuestHandInPolicy::Spawn> usable;
    FactionTemplateEntry const* botFaction = bot->GetFactionTemplateEntry();
    uint32 const mapId = bot->GetMapId();

    auto add = [&](std::vector<EnderSpawn> const& spawns, uint32 enderFaction)
    {
        if (!FriendlyEnough(botFaction, enderFaction))
            return;
        for (EnderSpawn const& ender : spawns)
            if ((anyMap || ender.spawn.map == mapId) && QuestHubSearch::EventSpawnShown(ender.events, active))
                usable.push_back(ender.spawn);
    };

    for (auto b = sObjectMgr->GetCreatureQuestInvolvedRelationReverseBounds(questId); b.first != b.second; ++b.first)
    {
        auto const spawns = creatureSpawns.find(b.first->second);
        CreatureTemplate const* tmpl = sObjectMgr->GetCreatureTemplate(b.first->second);
        if (spawns != creatureSpawns.end() && tmpl)
            add(spawns->second, tmpl->faction_A);
    }
    for (auto b = sObjectMgr->GetGOQuestInvolvedRelationReverseBounds(questId); b.first != b.second; ++b.first)
    {
        auto const spawns = gameObjectSpawns.find(b.first->second);
        GameObjectTemplate const* tmpl = sObjectMgr->GetGameObjectTemplate(b.first->second);
        if (spawns != gameObjectSpawns.end() && tmpl)
            add(spawns->second, tmpl->faction);
    }
    return usable;
}

std::string EnderName(QuestHandInPolicy::Spawn const& spawn)
{
    if (spawn.gameObject)
    {
        GameObjectTemplate const* tmpl = sObjectMgr->GetGameObjectTemplate(spawn.entry);
        return tmpl ? tmpl->name : std::to_string(spawn.entry);
    }
    CreatureTemplate const* tmpl = sObjectMgr->GetCreatureTemplate(spawn.entry);
    return tmpl ? tmpl->Name : std::to_string(spawn.entry);
}

// BT-931 review: a spawn of one of the quest's enders (creature or object, any phase) stands within `yards` of (x, y) on
// `map` in the data.
bool SpawnNear(uint32 questId, uint32 map, float x, float y, float yards)
{
    std::call_once(indexOnce, Build);
    auto near = [&](std::unordered_map<uint32, std::vector<SpawnPoint>> const& index, uint32 entry)
    {
        auto const spawns = index.find(entry);
        if (spawns == index.end())
            return false;
        for (SpawnPoint const& spawn : spawns->second)
            if (spawn.map == map && (spawn.x - x) * (spawn.x - x) + (spawn.y - y) * (spawn.y - y) <= yards * yards)
                return true;
        return false;
    };
    for (auto b = sObjectMgr->GetCreatureQuestInvolvedRelationReverseBounds(questId); b.first != b.second; ++b.first)
        if (near(creatureSpawnsAnyPhase, b.first->second))
            return true;
    for (auto b = sObjectMgr->GetGOQuestInvolvedRelationReverseBounds(questId); b.first != b.second; ++b.first)
        if (near(gameObjectSpawnsAnyPhase, b.first->second))
            return true;
    return false;
}

std::string ZoneName(uint32 zoneId)
{
    AreaTableEntry const* area = GetAreaEntryByAreaID(zoneId);
    return area && area->m_AreaName ? std::string(area->m_AreaName) : std::to_string(zoneId);
}
}  // namespace QuestEnderIndex


bool NewRpgBaseAction::AuctionTripOwns(WorldPosition const& dest)
{
    NewRpgInfo const& info = botAI->GetRpgInfo();
    return info.auctionTripActive && info.auctionTripDest == dest;
}

void NewRpgBaseAction::EndAuctionTrip(char const* reason)
{
    NewRpgInfo& info = botAI->GetRpgInfo();
    if (!info.auctionTripActive) return;
    if (info.auctionTripFlight) BotAuction::ReleaseFlightTrip(bot->GetGUIDLow());
    info.auctionTripFlight = false;
    info.auctionTripActive = false;
    info.auctionTripFinished = true;
    info.lastAuctionTripMs = getMSTime();
    SF_LOG_INFO("playerbots", "[AUCTION] trip %s ends: %s", bot->GetName().c_str(), reason);
}

bool NewRpgBaseAction::HandInTripOwns(WorldPosition const& dest)
{
    if (botAI->GetHandInTrip().active && botAI->GetHandInTrip().flightActive)
        return true;
    return QuestHandInPolicy::SameDest(botAI->GetHandInTrip(), dest.GetMapId(), dest.GetPositionX(),
                                       dest.GetPositionY());
}

std::string NewRpgBaseAction::QuestTripDiagnostics(WorldPosition const& dest)
{
    NewRpgInfo const& info = botAI->GetRpgInfo();
    QuestMoveProgress::Watch const& leg = info.moveFarProgress;
    char text[640];
    std::snprintf(text, sizeof(text),
                  " map=%u pos=(%.1f,%.1f,%.1f) dest_map=%u dest=(%.1f,%.1f,%.1f) leg_known=%u leg=(%.1f,%.1f,%.1f) path_type=%d spline=%u"
                  " exit=%s calls=%u stale_resets=%u detour_ticks=%u core_moving=%u",
                  bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), dest.GetMapId(),
                  dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), unsigned(leg.hasTarget),
                  leg.x, leg.y, leg.z, info.moveFarPathType, unsigned(bot->movespline && !bot->movespline->Finalized()),
                  MoveFarTrace::Name(info.moveFarExit), info.moveFarCalls, info.moveFarStaleResets,
                  info.giverDetourSerial == info.serial ? info.giverDetourTicks : 0u,
                  unsigned(bot->isMoving()));
    return text;
}

void NewRpgBaseAction::HandInFlightFallback(char const* why)
{
    QuestHandInPolicy::Trip& trip = botAI->GetHandInTrip();
    if (!trip.active || !trip.flightActive)
        return;
    trip.flightActive = false;
    botAI->GetHandInFlightFailures().insert(trip.questId);
    SF_LOG_INFO("playerbots", "[QUEST] %s flight fell back: %s, quest %u", bot->GetName().c_str(), why, trip.questId);
    Quest const* quest = sObjectMgr->GetQuestTemplate(trip.questId);
    if (quest)
        botAI->GetRpgInfo().ChangeToDoQuest(trip.questId, quest);
    else
        botAI->GetRpgInfo().ChangeToIdle();
}

void NewRpgBaseAction::FailHandInTrip(char const* why)
{
    QuestHandInPolicy::Trip& trip = botAI->GetHandInTrip();
    if (!trip.active)
        return;

    uint32 const questId = trip.questId;
    QuestRetryPolicy::Failure& failure = botAI->GetQuestRetries()[questId];
    QuestRetryPolicy::RecordFailure(failure, getMSTime(), bot->GetZoneId(), bot->getLevel(), true,
                                    QuestRetryPolicy::IsStuckReason(why));
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    float const left = trip.ender.map == bot->GetMapId()
                           ? bot->GetExactDist(trip.ender.x, trip.ender.y, trip.ender.z)
                           : -1.0f;
    if (!std::strcmp(why, "no walk path and no flight"))
        SF_LOG_INFO("playerbots", "[QUEST] %s gives up early: no walk path and no flight, quest %u, %.0f yd left",
                    bot->GetName().c_str(), questId, left);
    else
        SF_LOG_INFO("playerbots",
                    "[QUEST] %s gives up the trip to %s to hand in %u %s: %s, %.0f yd left, failed tries %u, %us of %us used%s moved=%.0f",
                    bot->GetName().c_str(), QuestEnderIndex::EnderName(trip.ender).c_str(), questId,
                    quest ? quest->GetTitle().c_str() : "", why, left, failure.tries,
                    (botAI->GetQuestClockMs() - trip.startMs) / IN_MILLISECONDS, trip.budgetMs / IN_MILLISECONDS,
                    QuestTripDiagnostics(WorldPosition(trip.ender.map, trip.ender.x, trip.ender.y, trip.ender.z)).c_str(),
                    trip.startNoted && trip.startMap == bot->GetMapId() ? bot->GetExactDist2d(trip.startX, trip.startY) : -1.0f);
    if (BugSquad::Enabled() && !std::strcmp(why, "no walk path and no flight"))
        BugSquadChecks::OnObjective(bot, "quest", questId, why, failure.tries,
                                    QuestTripDiagnostics(WorldPosition(trip.ender.map, trip.ender.x, trip.ender.y, trip.ender.z)), true);
    // BT-831: a trip that ended where it began says this spot is a trap for the bot, whatever the ender. BT-924: with
    // AiPlayerbot.QuestSpotEscalateEnable one give-up that ended here because the bot could not get on (a stuck reason,
    // no route out of here, out of time where it began) holds the spot, whether the trip walked here or began here, and
    // a spot held again soon after its last hold is held twice as long (10 to 80 minutes of play).
    bool const escalate = sPlayerbotAIConfig->questSpotEscalateEnable;
    bool const stoodStill =
        trip.startNoted && TripSpotBook::NoProgress(trip.startMap, trip.startX, trip.startY, bot->GetMapId(),
                                                    bot->GetPositionX(), bot->GetPositionY());
    bool const counts = escalate ? QuestRetryPolicy::IsStuckReason(why) ||
                                       (stoodStill && QuestRetryPolicy::IsSpotReason(why))
                                 : stoodStill && QuestRetryPolicy::IsStuckReason(why);
    uint32 const spotHoldMs = sPlayerbotAIConfig->questTripSpotBookEnable && counts
                                  ? TripSpotBook::NoteStationary(botAI->GetTripSpots(), bot->GetMapId(), bot->GetPositionX(),
                                                                 bot->GetPositionY(), botAI->GetQuestClockMs(), escalate)
                                  : 0;
    if (spotHoldMs && escalate)
        SF_LOG_INFO("playerbots", "[QUEST] %s starts no hand-in trip from here for %u minutes: a trip gave up here (%s), at (%.1f,%.1f,%.1f) map %u",
                    bot->GetName().c_str(), spotHoldMs / 60000, why, bot->GetPositionX(), bot->GetPositionY(),
                    bot->GetPositionZ(), bot->GetMapId());
    else if (spotHoldMs)
        SF_LOG_INFO("playerbots", "[QUEST] %s starts no hand-in trip from here for %u minutes: %u trips ended within %.0f yd of where they began, at (%.1f,%.1f,%.1f) map %u",
                    bot->GetName().c_str(), spotHoldMs / 60000, TripSpotBook::FAIL_LIMIT,
                    TripSpotBook::NO_PROGRESS_YARDS, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                    bot->GetMapId());
    // BT-787: a far trip that could not get there counts against its ender for every bot.
    if (sPlayerbotAIConfig->questFarHandInBookEnable && FarTripBook::CountsAsUnreachable(why) &&
        FarHandInPolicy::IsFar(trip.startDist, trip.crossMap, sPlayerbotAIConfig->questFarHandInYards) &&
        QuestFarTrips::NoteFailure(trip.ender))
        SF_LOG_INFO("playerbots", "[QUEST] far trips to %s (%s, spawn %u) are closed for %u minutes after %u failed trips",
                    QuestEnderIndex::EnderName(trip.ender).c_str(), trip.ender.gameObject ? "object" : "creature",
                    trip.ender.spawnId, FarTripBook::CLOSE_MS / 60000, FarTripBook::FAIL_LIMIT);
    trip = QuestHandInPolicy::Trip();
    botAI->GetRpgInfo().ChangeToIdle();
}

namespace
{
// A goal the logs print as (0,0,0) is no goal (a status without a destination).
bool NoGoal(WorldPosition const& goal)
{
    return goal == WorldPosition() || (goal.GetPositionX() == 0.0f && goal.GetPositionY() == 0.0f);
}
}  // namespace

bool NewRpgBaseAction::LoopGuardNote(LoopGuardPolicy::Kind kind, WorldPosition const& goal, uint32 costMs, char const* task,
                                     bool auctionTrip)
{
    if (!LoopGuardWatches(goal))
        return false;
    uint32 const now = getMSTime();
    LoopGuardPolicy::Verdict const verdict =
        LoopGuardPolicy::NoteFailure(botAI->GetTripSpots(), kind, bot->GetMapId(), bot->GetPositionX(),
                                     bot->GetPositionY(), goal.GetPositionX(), goal.GetPositionY(), goal.GetPositionZ(), now);
    if (!verdict.tripped)
        return false;
    uint32 const roll = urand(0, 0x7FFFFFFF);
    uint32 const idleMs = LoopGuardPolicy::IdleMs(roll);
    bool const sits = LoopGuardPolicy::IdleSits(roll);
    NewRpgInfo& info = botAI->GetRpgInfo();
    // BT-897: the second trip from about the same spot within an hour means the bot cannot get away from here. The stuck
    // teleport is only for a bot no real player can see, here or where it would land (BT-019), on a task that may
    // teleport: never a quest trip (BT-210: hand-in, item, interaction, exploration, quest work) or an auction trip
    // (bots reach the auction house by their own flight paths; `auctionTrip` was read before the trip was ended), and
    // only on solid ground.
    bool const stuckHere = LoopGuardPolicy::CountsForSpot(kind) &&
                           LoopGuardPolicy::NoteTripSpot(botAI->GetTripSpots(), bot->GetMapId(), bot->GetPositionX(),
                                                         bot->GetPositionY(), now);
    bool const questTask = botAI->GetHandInTrip().active || botAI->GetItemFetch().active ||
                           botAI->GetInteractTrip().active || info.GetStatus() == RPG_DO_QUEST ||
                           (task && (!std::strcmp(task, "hand-in") || !std::strcmp(task, "item") ||
                                     !std::strcmp(task, "item-fetch") || !std::strcmp(task, "interact") ||
                                     !std::strcmp(task, "interaction") || !std::strcmp(task, "explore") ||
                                     !std::strcmp(task, "objective")));
    bool const steady = bot->IsAlive() && !bot->IsInCombat() && !bot->IsInFlight() && !bot->GetTransport() &&
                        !bot->GetVehicle() && !bot->IsBeingTeleported();
    bool const teleportAllowed =
        LoopGuardPolicy::TeleportAllowed(questTask, auctionTrip || info.auctionTripActive, steady);
    float const sight = bot->GetMap()->GetVisibilityRange();
    bool const seenHere = stuckHere && botAI->HasPlayerNearby(sight);
    // The landing is read before the status changes (a grind cell's ground point lives in the GO_GRIND status).
    WorldPosition landing = stuckHere && teleportAllowed && !seenHere ? StuckTeleportTarget(bot, info, goal)
                                                                      : WorldPosition();
    bool const seenAtLanding = landing != WorldPosition() && botAI->HasPlayerNearby(&landing, sight);
    LoopGuardPolicy::Recovery const recovery =
        LoopGuardPolicy::ChooseRecovery(stuckHere, seenHere || seenAtLanding, teleportAllowed);
    SF_LOG_INFO("playerbots", "[LOOPGUARD] bot=%s kind=%s map=%u spot=(%.1f,%.1f,%.1f) goal=(%.1f,%.1f,%.1f) task=%s fails=%u seconds=%u hold=%um held_before=%u action=%s idle=%us %s",
                bot->GetName().c_str(), LoopGuardPolicy::KindName(kind), bot->GetMapId(), bot->GetPositionX(),
                bot->GetPositionY(), bot->GetPositionZ(), goal.GetPositionX(), goal.GetPositionY(), goal.GetPositionZ(),
                task ? task : "none", verdict.fails, (verdict.loopMs + costMs) / IN_MILLISECONDS,
                verdict.holdMs / MINUTE / IN_MILLISECONDS, verdict.alreadyHeld ? 1u : 0u,
                LoopGuardPolicy::RecoveryName(recovery),
                recovery == LoopGuardPolicy::Recovery::Pause ? idleMs / IN_MILLISECONDS : 0u,
                recovery == LoopGuardPolicy::Recovery::Pause ? (sits ? "sits" : "stands") : "moves");
    // The task is over: a hand-in, item, interaction or exploration trip counts as stuck on the way (the retry book
    // keeps the quest off; each call does nothing when its trip is not running), an auction trip ends; then the bot
    // pauses where it is (or recovers, above) and the next status draw picks other work.
    if (botAI->GetHandInTrip().active)
        FailHandInTrip(QuestRetryPolicy::STUCK_ON_THE_WAY);
    FailItemFetch(QuestRetryPolicy::STUCK_ON_THE_WAY);
    FailInteractTrip(QuestRetryPolicy::STUCK_ON_THE_WAY);
    FailExploreTrip(QuestRetryPolicy::STUCK_ON_THE_WAY);
    if (info.auctionTripActive)
        EndAuctionTrip("abandoned: loop guard");
    bot->StopMoving();
    bot->GetMotionMaster()->Clear();
    AI_VALUE(LastMovement&, "last movement").clear();
    switch (recovery)
    {
        case LoopGuardPolicy::Recovery::UnseenTeleport:
            info.ChangeToIdle();
            SF_LOG_DEBUG("playerbots",
                "[New RPG] Teleport %s from (%f,%f,%f,%u) to (%f,%f,%f,%u) as it stuck when moving far - Zone: %u landz=%.1f fly=%d",
                bot->GetName().c_str(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId(),
                goal.GetPositionX(), goal.GetPositionY(), goal.GetPositionZ(), goal.GetMapId(), bot->GetZoneId(),
                landing.GetPositionZ(), bot->IsFlying() ? 1 : 0);
            bot->RemoveAurasWithInterruptFlags(
                SpellAuraInterruptFlags(AURA_INTERRUPT_FLAG_TELEPORTED | AURA_INTERRUPT_FLAG_CHANGE_MAP));
            bot->TeleportTo(landing);
            break;
        case LoopGuardPolicy::Recovery::StepAside:
        {
            WorldPosition const here(bot);
            info.ChangeToIdle();
            PatrolNear(here, 20.0f);
            break;
        }
        case LoopGuardPolicy::Recovery::Pause:
            info.ChangeToRest(idleMs);
            if (sits)
                bot->SetStandState(UNIT_STAND_STATE_SIT);
            break;
    }
    return true;
}

bool NewRpgBaseAction::LoopGuardWatches(WorldPosition const& goal)
{
    return sPlayerbotAIConfig->walkLoopGuardEnable && !NoGoal(goal) && goal.GetMapId() == bot->GetMapId();
}

bool NewRpgBaseAction::LoopGuardHeld(WorldPosition const& goal)
{
    return LoopGuardWatches(goal) &&
           LoopGuardPolicy::GoalHeld(botAI->GetTripSpots(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
                                     goal.GetPositionX(), goal.GetPositionY(), goal.GetPositionZ(), getMSTime());
}

bool NewRpgBaseAction::EndHandInTripIfRoadClosed()
{
    QuestHandInPolicy::Trip const& trip = botAI->GetHandInTrip();
    float const farYards = sPlayerbotAIConfig->questFarHandInYards;
    if (!trip.active || !sPlayerbotAIConfig->questFarHandInBookEnable ||
        !FarHandInPolicy::IsFar(trip.startDist, trip.crossMap, farYards) || bot->IsInFlight() || bot->GetTransport() ||
        bot->IsBeingTeleported())
        return false;
    bool const otherMap = trip.ender.map != bot->GetMapId();
    float const left = otherMap ? -1.0f : bot->GetExactDist2d(trip.ender.x, trip.ender.y);
    if (!FarTripBook::InFlightMustEnd(true, true, QuestFarTrips::Closed(trip.ender), left, otherMap, farYards))
        return false;
    FailHandInTrip(QuestRetryPolicy::ENDER_CLOSED);
    return true;
}

void NewRpgBaseAction::NoteTripStart(QuestHandInPolicy::Trip& trip)
{
    trip.startNoted = true;
    trip.startMap = bot->GetMapId();
    trip.startX = bot->GetPositionX();
    trip.startY = bot->GetPositionY();
}

uint32 NewRpgBaseAction::FailQuestWorkStoodStill()
{
    auto const* data = std::get_if<NewRpgInfo::DoQuest>(&botAI->GetRpgInfo().data);
    if (!data || !data->questId)
        return 0;

    uint32 const questId = data->questId;
    char const* const why = QuestRetryPolicy::STOOD_STILL;
    if (botAI->GetHandInTrip().active && botAI->GetHandInTrip().questId == questId)
        FailHandInTrip(why);
    else if (botAI->GetItemFetch().active && botAI->GetItemFetch().questId == questId)
        FailItemFetch(why);
    else if (botAI->GetInteractTrip().active && botAI->GetInteractTrip().questId == questId)
        FailInteractTrip(why);
    else if (data->exploreTrigger)
        FailExploreTrip(why);
    else
    {
        // The plain walk to an objective or a hand-in point: the same entry the retry book keeps for a POI visit that
        // brought no progress (BT-208). A complete quest is only retried, an incomplete one is dropped after three.
        QuestRetryPolicy::Failure& failure = botAI->GetQuestRetries()[questId];
        bool const complete = bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE;
        bool const abandon = QuestRetryPolicy::RecordFailure(failure, getMSTime(), bot->GetZoneId(), bot->getLevel(),
                                                             complete, true);
        uint32 const tries = failure.tries;
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        SF_LOG_INFO("playerbots", "[QUEST] %s gives up the walk to the %s of %u %s: %s, failed tries %u%s",
                    bot->GetName().c_str(), complete ? "hand-in point" : "objective", questId,
                    quest ? quest->GetTitle().c_str() : "", why, tries, QuestTripDiagnostics(data->pos).c_str());
        if (BugSquad::Enabled())
            BugSquadChecks::OnObjective(bot, "quest", questId, why, tries, QuestTripDiagnostics(data->pos), true);
        // BT-963: a walk without any position: how often the action ran and where its last run stopped.
        if (data->pos == WorldPosition())
            SF_LOG_INFO("playerbots", "[QUEST] %s no-position check for %u: steps %u, objective %d, stopped at %s",
                        bot->GetName().c_str(), questId, data->steps, data->objectiveIdx, data->stop);
        // BT-931: it stood still on the hand-in point itself (Gilneas 14098: on the point, the ender phased away).
        if (complete && data->objectiveIdx == -1 && NoteHandInPointVisit(questId, data->pos))
            return questId;
        if (abandon && bot->GetQuestStatus(questId) == QUEST_STATUS_INCOMPLETE &&
            (!BugSquad::Enabled() || BugSquadChecks::BeforeAbandon(bot, botAI, questId, why, &data->pos)) && DropQuest(questId))
        {
            botAI->GetRpgStatistic().questAbandoned++;
            SF_LOG_INFO("playerbots", "[QUEST] %s abandons %u %s after %u failed tries", bot->GetName().c_str(),
                        questId, quest ? quest->GetTitle().c_str() : "", tries);
        }
    }
    return questId;
}

// Gear audit 2026-12-06: the quest pays an armor piece or weapon the bot can use as an upgrade (a choice or a fixed reward).
// Asked only for a candidate that passed the other checks; the usage value of each item is cached by the value context.
static bool QuestPaysUsableGear(PlayerbotAI* botAI, Player* bot, Quest const* quest)
{
    auto usable = [&](uint32 itemId)
    {
        ItemTemplate const* proto = itemId ? sObjectMgr->GetItemTemplate(itemId) : nullptr;
        return proto && GearGap::IsUsableUpgrade(botAI, bot, proto);
    };
    for (uint32 i = 0; i < quest->GetRewChoiceItemsCount(); ++i)
        if (usable(quest->RewardChoiceItemId[i]))
            return true;
    for (uint32 i = 0; i < quest->GetRewItemsCount(); ++i)
        if (usable(quest->RewardItemId[i]))
            return true;
    return false;
}

bool NewRpgBaseAction::AbandonStaleFarQuest(uint32 questId, uint32 since)
{
    uint32 const days = sPlayerbotAIConfig->questBacklogAbandonDays;
    uint32 const nowSec = uint32(std::time(nullptr));
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (!quest || !days)
        return false;
    bool const outgrown = QuestBacklogPolicy::Outgrown(bot->getLevel(), bot->GetQuestLevel(quest));
    if (QuestBacklogPolicy::Age(since, nowSec) < QuestBacklogPolicy::WaitSeconds(days, outgrown))
        return false;
    // Include phased spawns in the near check: a nearby alternative must not be lost.
    if (QuestEnderIndex::SpawnNear(questId, bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
                                   QuestBacklogPolicy::NEAR_ENDER_YARDS))
        return false;

    GameEventMgr::ActiveEvents const active = QuestHubSearch::ActiveEventsSnapshot();
    float const farYards = sPlayerbotAIConfig->questFarHandInYards;
    std::vector<QuestHandInPolicy::Spawn> const here = QuestEnderIndex::UsableSpawns(bot, questId, active);
    int const nearest = QuestHandInPolicy::NearestSpawn(here, bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY());
    float yards = -1.0f;
    QuestBacklogPolicy::StaleFacts facts;
    facts.since = since;
    facts.now = nowSec;
    facts.exempt = QuestEnderGonePolicy::Exempt(quest->GetRequiredClasses(), quest->GetRequiredSkill());
    facts.outgrown = outgrown;
    // Only an upgrade protects the quest: wearable but outgrown rewards would keep old breadcrumbs forever.
    facts.usableGear = QuestPaysUsableGear(botAI, bot, quest);
    if (nearest >= 0)
    {
        yards = std::sqrt(QuestHandInPolicy::DistSq2d(here[nearest], bot->GetPositionX(), bot->GetPositionY()));
        uint32 const enderZone = sTerrainZones.ZoneIdAt(bot->GetMap(), here[nearest].x, here[nearest].y, here[nearest].z);
        facts.enderFar = FarHandInPolicy::IsFar(yards, false, farYards) ||
                         (enderZone && bot->GetZoneId() && enderZone != bot->GetZoneId());
    }
    else
        // No ender on this continent: far when one stands elsewhere; with none known at all the quest is left alone.
        facts.enderFar = !QuestEnderIndex::UsableSpawns(bot, questId, active, true).empty();
    if (!QuestBacklogPolicy::AbandonStale(facts, days) || !DropQuest(questId, true))
        return false;

    // The retry entry holds the quest for a day, so a giver in sight does not hand it out again at once.
    botAI->GetQuestRetries()[questId].goneAtMs = QuestEnderGonePolicy::GoneStamp(getMSTime());
    botAI->GetRpgStatistic().questAbandoned++;
    GearStat::Bump(GearStat::Totals().staleQuestsDropped);
    std::string const away = yards < 0.0f ? std::string("on another continent") : std::to_string(int(yards)) + " yd away";
    SF_LOG_INFO("playerbots", "[QUEST] %s drops completed quest %u %s: complete for %u days, its ender is %s, not taken again for %u hours",
                bot->GetName().c_str(), questId, quest->GetTitle().c_str(),
                QuestBacklogPolicy::Age(since, nowSec) / QuestBacklogPolicy::SECONDS_PER_DAY, away.c_str(),
                QuestEnderGonePolicy::GONE_HOLD_MS / (60 * 60 * 1000));
    return true;
}

void NewRpgBaseAction::CheckQuestBacklog()
{
    if (!QuestBacklog::Enabled() || !sRandomPlayerbotMgr->IsRandomBot(bot) || BotScenario::PickNearest(bot) ||
        bot->InBattleground() || !bot->GetMap() || bot->GetMap()->Instanceable() || bot->IsInFlight() ||
        bot->GetTransport() || bot->IsBeingTeleported())
        return;
    NewRpgInfo& info = botAI->GetRpgInfo();
    uint32 const now = getMSTime();
    if (!QuestBacklogPolicy::CheckDue(info.lastBacklogCheckMs, now))
        return;
    info.lastBacklogCheckMs = now ? now : 1;
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 const questId = bot->GetQuestSlotQuestId(slot);
        if (!questId || bot->GetQuestStatus(questId) != QUEST_STATUS_COMPLETE)
            continue;
        uint32 const since = QuestBacklog::Stamp(bot, questId);
        // A trip already underway must finish or fail normally.
        if (botAI->GetHandInTrip().active && botAI->GetHandInTrip().questId == questId)
            continue;
        AbandonStaleFarQuest(questId, since);
    }
}

bool NewRpgBaseAction::StartQuestHandInTrip()
{
    // Off in a deterministic .botscenario (pick=nearest) so those legs keep their own picks (as the quest hub search).
    if (BotScenario::PickNearest(bot) || bot->InBattleground() || !bot->GetMap() || bot->GetMap()->Instanceable() ||
        bot->IsInFlight() || bot->GetTransport() || bot->IsBeingTeleported())
        return false;

    NewRpgInfo& info = botAI->GetRpgInfo();
    QuestHandInPolicy::Trip& trip = botAI->GetHandInTrip();
    // BT-230: minutes of play, not wall time (QuestClockPolicy.h).
    uint32 const now = botAI->GetQuestClockMs();
    if (trip.active)
    {
        Quest const* quest = sObjectMgr->GetQuestTemplate(trip.questId);
        // Handed in or dropped by another path, or moved off the continent (a refresh, a death on another map).
        if (!quest || bot->GetQuestStatus(trip.questId) != QUEST_STATUS_COMPLETE ||
            (!trip.crossMap && trip.ender.map != bot->GetMapId()))
            trip = QuestHandInPolicy::Trip();
        else
        {
            // BT-374: time spent away from the trip (a dungeon, a group) does not count against it.
            QuestHandInPolicy::Resume(trip, now);
            if (QuestHandInPolicy::Expired(trip, now))
                FailHandInTrip(QuestHandInPolicy::StepName(QuestHandInPolicy::Step::Expired));
            else
            {
                // Another status (a repair trip, the 30-minute DO_QUEST limit) interrupted the trip: go on with it.
                info.ChangeToDoQuest(trip.questId, quest);
                return true;
            }
        }
    }

    if (!(bot->GetPhaseMask() & PHASEMASK_NORMAL))
        return false;

    // BT-831: two trips of this bot ended without moving from this spot; other work takes the bot away first.
    if (sPlayerbotAIConfig->questTripSpotBookEnable &&
        TripSpotBook::Held(botAI->GetTripSpots(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), now))
        return false;

    GameEventMgr::ActiveEvents const active = QuestHubSearch::ActiveEventsSnapshot();
    std::vector<QuestHandInPolicy::Candidate> candidates;
    std::vector<QuestHandInPolicy::Candidate> crossMapCandidates;
    bool const crossMapRoutes = RoamTransport::Enabled();
    bool const backlog = QuestBacklog::Enabled();
    uint32 const nowSec = uint32(std::time(nullptr));
    // BT-786: a far hand-in waits while the log holds other quest work in reach. The log is walked at most once per
    // call, and only for a far candidate.
    uint32 questsInLog = 0;
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        if (bot->GetQuestSlotQuestId(slot))
            ++questsInLog;
    int workInReach = -1;
    auto farHandInWaits = [&](uint32 questId, Quest const* quest, QuestHandInPolicy::Spawn const& spawn, float dist,
                              bool crossMap)
    {
        bool const waits = FarHandInPolicy::Defer(
            sPlayerbotAIConfig->questFarHandInDeferEnable, dist, crossMap, questsInLog,
            sPlayerbotAIConfig->questFarHandInYards,
            [&]
            {
                if (workInReach < 0)
                    workInReach = QuestWorkInReach() ? 1 : 0;
                return workInReach == 1;
            });
        if (waits)
        {
            uint32& lastLog = botAI->GetFarDeferLog()[questId];
            if (FarHandInPolicy::DeferLogDue(lastLog, now))
            {
                lastLog = now;
                std::string const away = crossMap ? std::string("on another continent") : std::to_string(int(dist)) + " yd away";
                SF_LOG_INFO("playerbots", "[QUEST] %s puts off the hand-in of %u %s to %s: %s, other quests in reach",
                            bot->GetName().c_str(), questId, quest->GetTitle().c_str(),
                            QuestEnderIndex::EnderName(spawn).c_str(), away.c_str());
            }
        }
        return waits;
    };
    // BT-791: with AiPlayerbot.QuestFarTripsNeedFlightPath a far hand-in waits until a flight path the bot knows covers it.
    auto flightPathMissing = [&](uint32 questId, Quest const* quest, QuestHandInPolicy::Spawn const& spawn, float dist,
                                 bool crossMap)
    {
        // Gear audit 2026-12-06: the quest had its day to meet a flight master; the far-trip book guards the ender from here on.
        if (backlog && sPlayerbotAIConfig->questFarTripsNeedFlightPath &&
            QuestBacklogPolicy::FlightWaitOver(QuestBacklog::SinceOf(bot, questId), nowSec,
                                               sPlayerbotAIConfig->questBacklogFlightWaitHours))
        {
            GearStat::Bump(GearStat::Totals().flightWaitCappedPicks);
            return false;
        }
        bool const waits = FarTripFlightPolicy::WaitsForFlightPath(
            sPlayerbotAIConfig->questFarTripsNeedFlightPath, dist, crossMap, questsInLog, sPlayerbotAIConfig->questFarHandInYards,
            [&] { return FlightNetwork::Covers(bot, botAI, spawn, crossMap, now); });
        if (waits)
        {
            uint32& lastLog = botAI->GetFlightWaitLog()[questId];
            if (FarHandInPolicy::DeferLogDue(lastLog, now))
            {
                lastLog = now;
                std::string const away = crossMap ? std::string("on another continent") : std::to_string(int(dist)) + " yd away";
                SF_LOG_INFO("playerbots", "[QUEST] %s waits for a flight path to hand in %u %s: %s, to %s",
                            bot->GetName().c_str(), questId, quest->GetTitle().c_str(), away.c_str(),
                            QuestEnderIndex::EnderName(spawn).c_str());
            }
        }
        return waits;
    };
    for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
    {
        uint32 const questId = bot->GetQuestSlotQuestId(slot);
        if (!questId || bot->GetQuestStatus(questId) != QUEST_STATUS_COMPLETE)
            continue;
        if (QuestRetryWaiting(questId))
            continue;
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest || !CanRewardQuestAC(bot, quest))
            continue;

        // After a failed try (the ender's spawn here may be phased away), a hand-in POI in reach is left to the
        // DO_QUEST pick, which may meet a phased ender near it.
        auto const failed = botAI->GetQuestRetries().find(questId);
        if (failed != botAI->GetQuestRetries().end() && failed->second.tries)
        {
            std::vector<POIInfo> poiInfo;
            if (GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
                continue;
        }

        std::vector<QuestHandInPolicy::Spawn> const spawns = QuestEnderIndex::UsableSpawns(bot, questId, active);
        // BT-787: a spawn the book has closed for far trips is no candidate; near ones stay.
        bool const bookOn = sPlayerbotAIConfig->questFarHandInBookEnable;
        float const farYards = sPlayerbotAIConfig->questFarHandInYards;
        int const nearest = QuestHandInPolicy::NearestOpenSpawn(
            spawns, bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
            [&](QuestHandInPolicy::Spawn const& spawn, float dist)
            { return bookOn && FarHandInPolicy::IsFar(dist, false, farYards) && QuestFarTrips::Closed(spawn); });
        if (nearest < 0 && QuestHandInPolicy::NearestSpawn(spawns, bot->GetMapId(), bot->GetPositionX(),
                                                           bot->GetPositionY()) >= 0)
            continue;  // every ender spawn on this continent is closed to far trips
        if (nearest < 0)
        {
            // BT-375: no ender on this continent; one on another is a sea voyage, made only at the quest's level.
            if (crossMapRoutes && !BotQuestIsLowLevel(bot, quest))
            {
                std::vector<QuestHandInPolicy::Spawn> const far =
                    QuestEnderIndex::UsableSpawns(bot, questId, active, true);
                // BT-380: only an ender the travel graph can reach from here. With the graph off (the module default)
                // every trip ended seven seconds later in "no route to the ender's continent" (427 of the 623 give-ups
                // of 2026-11-17) and went into the retry book for nothing.
                int const reachable = QuestHandInPolicy::FirstReachable(
                    far, [this, bookOn](QuestHandInPolicy::Spawn const& spawn)
                    {
                        return !(bookOn && QuestFarTrips::Closed(spawn)) &&
                               RoamTransport::CrossMapRouteKnown(bot, WorldPosition(spawn.map, spawn.x, spawn.y, spawn.z));
                    });
                if (reachable >= 0 && !farHandInWaits(questId, quest, far[reachable], -1.0f, true) &&
                    !flightPathMissing(questId, quest, far[reachable], -1.0f, true))
                {
                    QuestHandInPolicy::Candidate candidate;
                    candidate.questId = questId;
                    candidate.spawn = far[reachable];
                    candidate.dist = -1.0f;
                    crossMapCandidates.push_back(candidate);
                }
            }
            continue;
        }
        QuestHandInPolicy::Candidate candidate;
        candidate.questId = questId;
        candidate.spawn = spawns[nearest];
        candidate.dist = std::sqrt(QuestHandInPolicy::DistSq2d(candidate.spawn, bot->GetPositionX(), bot->GetPositionY()));
        // BT-231: no long walk back for a quest the bot has outgrown; it is handed in when the bot passes by.
        if (!QuestHandInPolicy::WorthTheTrip(candidate.dist, BotQuestIsLowLevel(bot, quest)))
            continue;
        if (farHandInWaits(questId, quest, candidate.spawn, candidate.dist, false) ||
            flightPathMissing(questId, quest, candidate.spawn, candidate.dist, false))
            continue;
        candidate.gearReward = backlog && QuestPaysUsableGear(botAI, bot, quest);
        candidates.push_back(candidate);
    }

    int const pick = QuestHandInPolicy::PickCandidate(candidates);
    if (pick < 0)
    {
        int const far = QuestHandInPolicy::PickCrossMap(crossMapCandidates);
        if (far < 0)
            return false;
        QuestHandInPolicy::Candidate const& chosen = crossMapCandidates[far];
        Quest const* quest = sObjectMgr->GetQuestTemplate(chosen.questId);
        // The quest's own zone names the destination: a zone lookup on another map would load its terrain here.
        uint32 const zone = quest->GetZoneOrSort() > 0 ? uint32(quest->GetZoneOrSort()) : 0;
        trip = QuestHandInPolicy::StartCrossMap(chosen, zone, now);
        NoteTripStart(trip);
        SF_LOG_INFO("playerbots", "[QUEST] %s travels to %s (%s, map %u) to hand in %u %s, on another continent",
                    bot->GetName().c_str(), QuestEnderIndex::EnderName(chosen.spawn).c_str(),
                    QuestEnderIndex::ZoneName(zone).c_str(), chosen.spawn.map, chosen.questId, quest->GetTitle().c_str());
        info.ChangeToDoQuest(chosen.questId, quest);
        return true;
    }

    QuestHandInPolicy::Candidate const& chosen = candidates[pick];
    if (chosen.gearReward)
        GearStat::Bump(GearStat::Totals().handInGearRewardPicks);
    Quest const* quest = sObjectMgr->GetQuestTemplate(chosen.questId);
    uint32 const zone = sTerrainZones.ZoneIdAt(bot->GetMap(), chosen.spawn.x, chosen.spawn.y, chosen.spawn.z);
    trip = QuestHandInPolicy::Start(chosen, zone, now);
    NoteTripStart(trip);
    SF_LOG_INFO("playerbots", "[QUEST] %s travels to %s (%s) to hand in %u %s, %.0f yd away",
                bot->GetName().c_str(), QuestEnderIndex::EnderName(chosen.spawn).c_str(),
                QuestEnderIndex::ZoneName(zone).c_str(), chosen.questId, quest->GetTitle().c_str(), chosen.dist);
    info.ChangeToDoQuest(chosen.questId, quest);
    return true;
}

// The activity numbers PlaystylePolicy::ActivityOfStatus maps are the enum's values.
static_assert(RPG_GO_GRIND == 1 && RPG_GO_CAMP == 2 && RPG_WANDER_RANDOM == 3 && RPG_WANDER_NPC == 4 && RPG_DO_QUEST == 5 &&
                  RPG_TRAVEL_FLIGHT == 6 && RPG_REST == 7 && RPG_OUTDOOR_PVP == 8 && RPG_DUEL_SPOT == 9 && RPG_DO_GATHER == 10,
    "PlaystylePolicy::ActivityOfStatus follows the NewRpgStatus values");

// The draw weight of a status for this bot: the global RpgStatusProbWeight, leaned by the bot's lasting playstyle when
// AiPlayerbot.Social.Playstyle.Enable is on (design decision 0033 point 15). A weight of 0 stays 0.
static int32 DrawWeight(Player* bot, NewRpgStatus status, bool firstRankNeed = false, bool craftNeed = false)
{
    int32 base = sPlayerbotAIConfig->RpgStatusProbWeight[status];
    // BT-811: a bot with a trade to learn or a recipe to craft draws the wandering status (the town errands) more often.
    if (status == RPG_WANDER_NPC)
        base = ProfessionTrainerPolicy::WanderNpcWeight(base, firstRankNeed, craftNeed);
    PlaystylePolicy::Activity activity = PlaystylePolicy::Activity::DoQuest;
    if (base <= 0 || !sPlayerbotAIConfig->socialPlaystyleEnable || !bot || !SocialLog::InScope(bot) ||
        !PlaystylePolicy::ActivityOfStatus(status, activity))
        return base;

    PlaystylePolicy::Style const style = PlaystylePolicy::StyleFor(bot->GetGUIDLow(), sPlayerbotAIConfig->socialPlaystyleShares);
    return int32(PlaystylePolicy::ScaledWeight(uint32(base), style, activity, sPlayerbotAIConfig->socialPlaystyleStrength));
}

bool NewRpgBaseAction::RandomChangeStatus(std::vector<NewRpgStatus> candidateStatus)
{
    // Mirrors AC NewRpgBaseAction::RandomChangeStatus: pick from the candidate
    // statuses by RpgStatusProbWeight. RandomBotRpgChance is deliberately not
    // consulted here - in AC it drives RandomPlayerbotMgr's teleport/strategy
    // scheduling, not the RPG status machine.

    // HARNESS-SPEC-botscenario-v2 G2: .botscenario allow-mask - only the listed statuses may be
    // drawn (the other weights count as 0). No-op unless a scenario is running with a mask set.
    BotScenario::FilterStatuses(bot, candidateStatus);

    // #872 (#843 extension): a new draw ends any quest hub trip the previous one started.
    if (sPlayerbotAIConfig->rpgQuestHubSearchEnable)
        QuestHubSearch::ClearTrip(bot);

    // BT-811: what pulls the bot to a town: a profession of its pair to learn (BotTraining), a recipe to craft (BotCrafting).
    bool const firstRankNeed = BotTraining::FirstRankWanted(botAI, bot) != 0;
    bool craftNeed = false;
    if (!firstRankNeed)
    {
        std::vector<uint32> foci;
        craftNeed = BotCrafting::SkillVisitWanted(botAI, bot, foci);
    }
    // Gear audit 2026-12-06: a bot with empty or very poor slots draws the town errands a little more often (the gear errand).
    craftNeed = craftNeed || GearErrand::Wanted(bot);

    std::vector<NewRpgStatus> availableStatus;
    uint32 probSum = 0;
    for (NewRpgStatus status : candidateStatus)
    {
        if (DrawWeight(bot, status, firstRankNeed, craftNeed) == 0)
            continue;

        if (CheckRpgStatusAvailable(status))
        {
            availableStatus.push_back(status);
            probSum += DrawWeight(bot, status, firstRankNeed, craftNeed);
        }
    }

    // BT-231: with quest work in this zone the bot neither grinds instead nor flies off to a random zone of its level;
    // both come back once the zone's quests run out (QuestLevelingPolicy.h). Off in a deterministic .botscenario.
    if (!BotScenario::PickNearest(bot) &&
        std::find(availableStatus.begin(), availableStatus.end(), RPG_DO_QUEST) != availableStatus.end())
    {
        auto drawOf = [](NewRpgStatus status)
        {
            switch (status)
            {
                case RPG_DO_QUEST:
                    return QuestLevelingPolicy::Draw::Quest;
                case RPG_GO_GRIND:
                    return QuestLevelingPolicy::Draw::Grind;
                case RPG_TRAVEL_FLIGHT:
                    return QuestLevelingPolicy::Draw::Flight;
                default:
                    return QuestLevelingPolicy::Draw::Other;
            }
        };
        std::vector<NewRpgStatus> kept;
        probSum = 0;
        for (NewRpgStatus status : availableStatus)
        {
            if (!QuestLevelingPolicy::KeepInDraw(drawOf(status), true))
                continue;
            kept.push_back(status);
            probSum += DrawWeight(bot, status, firstRankNeed, craftNeed);
        }
        availableStatus.swap(kept);
    }

    // AC parity (issue #61): AC has no data-free fallback here - REST is always a candidate, so the
    // available list is never actually empty. Removed per the #61 port spec (section 4.1).

    // Safety check. Default to "rest" if all RPG weights = 0
    if (availableStatus.empty() || probSum == 0)
    {
        botAI->GetRpgInfo().ChangeToRest();
        bot->SetStandState(UNIT_STAND_STATE_SIT);
        return true;
    }
    uint32 rand = urand(1, probSum);
    uint32 accumulate = 0;
    NewRpgStatus chosenStatus = RPG_STATUS_END;
    for (NewRpgStatus status : availableStatus)
    {
        accumulate += DrawWeight(bot, status, firstRankNeed, craftNeed);
        if (accumulate >= rand)
        {
            chosenStatus = status;
            break;
        }
    }

    if (sPlayerbotAIConfig->socialPlaystyleEnable)
        SF_LOG_DEBUG("playerbots", "[SOCIAL] style %s: %s drew status %d", bot->GetName().c_str(),
            PlaystylePolicy::StyleName(PlaystylePolicy::StyleFor(bot->GetGUIDLow(), sPlayerbotAIConfig->socialPlaystyleShares)),
            int(chosenStatus));

    switch (chosenStatus)
    {
        case RPG_WANDER_RANDOM:
        {
            botAI->GetRpgInfo().ChangeToWanderRandom();
            return true;
        }
        case RPG_WANDER_NPC:
        {
            botAI->GetRpgInfo().ChangeToWanderNpc();
            return true;
        }
        case RPG_GO_GRIND:
        {
            WorldPosition pos = SelectRandomGrindPos(bot);
            if (pos != WorldPosition())
            {
                botAI->GetRpgInfo().ChangeToGoGrind(pos);
                BotScenario::LogTarget(bot, "grind", nullptr, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ());
                return true;
            }
            return false;
        }
        case RPG_GO_CAMP:
        {
            WorldPosition pos = SelectRandomCampPos(bot);
            if (pos != WorldPosition())
            {
                botAI->GetRpgInfo().ChangeToGoCamp(pos);
                BotScenario::LogTarget(bot, "camp", nullptr, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ());
                return true;
            }
            return false;
        }
        case RPG_DO_QUEST:
        {
            std::vector<uint32> availableQuests;
            std::vector<QuestLevelingPolicy::Tier> tiers;
            std::vector<float> poiDists;
            for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            {
                uint32 questId = bot->GetQuestSlotQuestId(slot);
                if (!questId)
                    continue;

                if (QuestRetryWaiting(questId))
                    continue;

                std::vector<POIInfo> poiInfo;
                if (GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
                {
                    availableQuests.push_back(questId);
                    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
                    tiers.push_back(QuestLevelingPolicy::QuestTier(
                        bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE, !quest || BotQuestIsLowLevel(bot, quest)));
                    float nearest = FLT_MAX;
                    for (POIInfo const& poi : poiInfo)
                        nearest = std::min(nearest, bot->GetExactDist2d(poi.pos.x, poi.pos.y));
                    poiDists.push_back(nearest);
                }
            }

            // BT-231: a hand-in first, then a quest at the bot's level, a low-level one last. BT-373: within the tier the
            // quest at hand (nearest POI), and a grey quest only when no giver nearby has one at the bot's level.
            std::vector<std::size_t> best = QuestLevelingPolicy::BestTier(tiers);
            bool const onlyGrey = !best.empty() && QuestLevelingPolicy::LookForBetterFirst(tiers[best.front()]);
            if (!best.empty() && !(onlyGrey && QuestHubSearch::Enabled(bot)))
            {
                std::vector<std::size_t> const near = BotScenario::PickNearest(bot)
                                                          ? best
                                                          : QuestLevelingPolicy::NearestOfTier(best, poiDists);
                uint32 questId = availableQuests[near[urand(0, near.size() - 1)]];
                if (Quest const* quest = sObjectMgr->GetQuestTemplate(questId))
                {
                    botAI->GetRpgInfo().ChangeToDoQuest(questId, quest);
                    return true;
                }
            }

            // MoP/Cata extension, owner 2026-10-16, #843 (see QuestHubSearch above): no doable quest in the log, so
            // go and take one - GO_CAMP travel to the giver, accepted there by AC's SearchQuestGiverAndAcceptOrReward.
            // BT-373: also when only low-level quests are left in reach.
            if ((availableQuests.empty() || onlyGrey) && QuestHubSearch::Enabled(bot))
            {
                auto canTake = [this](Quest const* quest)
                {
                    return bot->GetQuestStatus(quest->GetQuestId()) == QUEST_STATUS_NONE && !QuestRetryWaiting(quest->GetQuestId()) &&
                           bot->CanTakeQuest(quest, false) &&
                           bot->CanAddQuest(quest, false) && IsQuestWorthDoing(quest) && IsQuestCapableDoing(quest);
                };
                QuestHubSearch::Pick pick;
                if (QuestHubSearch::Find(bot, canTake, pick))
                {
                    QuestHubSearch::MarkTargeted(bot, pick);
                    botAI->GetRpgInfo().ChangeToGoCamp(pick.pos);
                    BotScenario::LogTarget(bot, "camp", nullptr, pick.pos.GetPositionX(), pick.pos.GetPositionY(),
                                           pick.pos.GetPositionZ());
                    SF_LOG_DEBUG("playerbots", "[New RPG] %s quest hub search -> giver %u quest %u dist %.0f",
                                 bot->GetName().c_str(), pick.entry, pick.questId, pick.dist);
                    if (pick.nextZone)
                    {
                        AreaTableEntry const* area = GetAreaEntryByAreaID(pick.nextZone);
                        Quest const* quest = sObjectMgr->GetQuestTemplate(pick.questId);
                        CreatureTemplate const* giver = sObjectMgr->GetCreatureTemplate(pick.entry);
                        SF_LOG_INFO("playerbots",
                                    "[QUEST] %s has no quest left in its zone and heads for %s (%s), %.0f yd away, for %u %s",
                                    bot->GetName().c_str(), giver ? giver->Name.c_str() : "a quest giver",
                                    area && area->m_AreaName ? area->m_AreaName : "another zone", pick.dist,
                                    pick.questId, quest ? quest->GetTitle().c_str() : "");
                    }
                    return true;
                }
            }

            // BT-373: no giver with a quest at the bot's level in reach; the grey quest at hand is still worth its walk.
            if (onlyGrey)
            {
                std::vector<std::size_t> const near = QuestLevelingPolicy::NearestOfTier(best, poiDists);
                uint32 const questId = availableQuests[near[urand(0, near.size() - 1)]];
                if (Quest const* quest = sObjectMgr->GetQuestTemplate(questId))
                {
                    botAI->GetRpgInfo().ChangeToDoQuest(questId, quest);
                    return true;
                }
            }

            return false;
        }
        case RPG_TRAVEL_FLIGHT:
        {
            uint32 flightMasterEntry = 0;
            WorldPosition flightMasterPos;
            std::vector<uint32> path;
            if (SelectRandomFlightTaxiNode(flightMasterEntry, flightMasterPos, path))
            {
                botAI->GetRpgInfo().ChangeToTravelFlight(flightMasterEntry, flightMasterPos, path);
                return true;
            }

            return false;
        }
        case RPG_IDLE:
        {
            botAI->GetRpgInfo().ChangeToIdle();
            return true;
        }
        case RPG_REST:
        {
            botAI->GetRpgInfo().ChangeToRest();
            bot->SetStandState(UNIT_STAND_STATE_SIT);
            return true;
        }
        case RPG_OUTDOOR_PVP:
        {
            // The outdoor-pvp sub-action lives in NewRpgAction.cpp; leaving capturePointSpawnId at
            // 0 makes the action pick its own objective on the first tick it runs.
            botAI->GetRpgInfo().ChangeToOutdoorPvp();
            return true;
        }
        case RPG_DO_GATHER:
        {
            botAI->GetRpgInfo().ChangeToDoGather();
            return true;
        }
        case RPG_DUEL_SPOT:
        {
            // #201 (#612): AC NewRpgBaseAction.cpp:1319-1322 (outdoor pvp) pattern.
            int32 idx = sDuelSpotMgr->SelectSpotFor(bot);
            if (idx < 0)
                return false;
            botAI->GetRpgInfo().ChangeToDuelSpot(uint32(idx));
            return true;
        }
        default:
        {
            botAI->GetRpgInfo().ChangeToRest();
            bot->SetStandState(UNIT_STAND_STATE_SIT);
            return true;
        }
    }
    return false;
}

namespace
{
// MoP 5.4.8 ships no src/server/game/Maps/AreaDefines.h, so AC's AREA_NAGRAND is not available
// by name; 3518 is the Nagrand zone id (Halaa, OutdoorPvPNA).
constexpr uint32 AREA_NAGRAND = 3518;
} // namespace

bool NewRpgBaseAction::CheckRpgStatusAvailable(NewRpgStatus status)
{
    // issue #97: the world-roaming layer must not run inside a battleground. It picks grind/camp
    // targets from the world farm cache, and inside a BG it selected spots on the battleground map
    // itself ("[New RPG] Bot Catha select random grind pos Map:489 X:949.9 Y:1459.2"), which walked
    // bots across the whole map - through the closed gates during WAIT_JOIN. "new rpg" is also
    // removed from the strategy set on entering a match (BGStrategyCheckAction); this is the central
    // guard so no stray call can start a world objective inside a match either.
    if (bot->InBattleground())
        return false;
    switch (status)
    {
        case RPG_IDLE:
        case RPG_REST:
            return true;
        case RPG_WANDER_RANDOM:
        {
            Unit* target = AI_VALUE(Unit*, "grind target");
            return target != nullptr;
        }
        case RPG_GO_GRIND:
        {
            WorldPosition pos = SelectRandomGrindPos(bot);
            return pos != WorldPosition();
        }
        case RPG_GO_CAMP:
        {
            WorldPosition pos = SelectRandomCampPos(bot);
            return pos != WorldPosition();
        }
        case RPG_WANDER_NPC:
        {
            // Upstream wants a handful of NPCs around before it is worth walking between them.
            GuidVector possibleTargets = AI_VALUE(GuidVector, "possible new rpg targets");
            // BT-778: a bot with a profession to learn may walk to its trainer from anywhere on its map.
            return ProfessionTrainerPolicy::WanderNpcAvailable(possibleTargets.size() >= 3, BotTraining::FirstRankWanted(botAI, bot) != 0);
        }
        case RPG_DO_QUEST:
        {
            for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            {
                uint32 questId = bot->GetQuestSlotQuestId(slot);
                if (!questId)
                    continue;

                if (QuestRetryWaiting(questId))
                    continue;

                std::vector<POIInfo> poiInfo;
                if (GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
                    return true;
            }

            // MoP/Cata extension, owner 2026-10-16, #843 (see QuestHubSearch above): DO_QUEST stays a candidate when a
            // giver in the bot's zone has a quest it can take now (RandomChangeStatus then travels there).
            if (QuestHubSearch::Enabled(bot))
            {
                auto canTake = [this](Quest const* quest)
                {
                    return bot->GetQuestStatus(quest->GetQuestId()) == QUEST_STATUS_NONE && !QuestRetryWaiting(quest->GetQuestId()) &&
                           bot->CanTakeQuest(quest, false) &&
                           bot->CanAddQuest(quest, false) && IsQuestWorthDoing(quest) && IsQuestCapableDoing(quest);
                };
                QuestHubSearch::Pick pick;
                if (QuestHubSearch::Find(bot, canTake, pick))
                    return true;
            }

            return false;
        }
        case RPG_TRAVEL_FLIGHT:
        {
            uint32 flightMasterEntry = 0;
            WorldPosition flightMasterPos;
            std::vector<uint32> path;
            return SelectRandomFlightTaxiNode(flightMasterEntry, flightMasterPos, path);
        }
        case RPG_OUTDOOR_PVP:
        {
            if (!bot->IsPvP())
                return false;
            uint32 zoneId = bot->GetZoneId();
            if (zoneId == AREA_NAGRAND)
                return false;

            OutdoorPvP* outdoorPvP = sOutdoorPvPMgr->GetOutdoorPvPToZoneId(zoneId);
            return outdoorPvP != nullptr;
        }
        case RPG_DO_GATHER:
        {
            if (!botAI->HasSkill(SKILL_HERBALISM) && !botAI->HasSkill(SKILL_MINING))
                return false;

            // No point farming with (nearly) full bags: the loot pipeline cannot store the harvest (StoreLootAction).
            if (AI_VALUE(uint8, "bag space") > 80)
                return false;

            return sGatherNodeMgr.HasUsableNodes(bot);
        }
        case RPG_DUEL_SPOT:
        {
            // #201 (#612): AC NewRpgBaseAction.cpp:1385-1395 (outdoor pvp) pattern.
            return sPlayerbotAIConfig->duelSpotEnable && botAI->HasStrategy("start duel", BOT_STATE_NON_COMBAT) &&
                   sDuelSpotMgr->SelectSpotFor(bot) >= 0;
        }
        default:
            return false;
    }
    return false;
}
