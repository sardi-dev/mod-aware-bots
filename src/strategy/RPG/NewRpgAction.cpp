/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 *
 * Ported from the mod-playerbots module for AzerothCore (Ai/World/Rpg/Action/NewRpgAction.cpp)
 * into the Legends of Azeroth Pandaria fork.
 */

#include "NewRpgAction.h"
#include "BotLfg.h"

#include "BotScenario.h"
#include "BotCompat_S.h"
#include "Creature.h"
#include "FoodRecovery.h"
#include "GameObject.h"
#include "Group.h"  // #201 (#612)
#include "LFGMgr.h"  // #201 (#612): sLFGMgr
#include "WaypointMovementGenerator.h"
#include "IVMapManager.h"
#include "Map.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "NewRpgBaseAction.h"
#include "BugSquad.h"
#include "BugSquadChecks.h"
#include "QuestPoiHeight.h"  // BT-926
#include "NewRpgDuelSpot.h"  // #201 (#612): sDuelSpotMgr
#include "BroadcastHelper.h"
#include "NewRpgStrategy.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "OutdoorPvP.h"
#include "OutdoorPvPMgr.h"
#include "PathGenerator.h"  // #399
#include "PlayerbotAI.h"
#include "PlayerbotTextMgr.h"  // #536
#include "Playerbots.h"
#include "Timer.h"
#include "WorldSession.h"
#include "NewRpgRoamTransport.h"  // #890 (beyond AC)
#include "BotRepair.h"  // #BT-015
#include "BankAction.h"
#include "BotSale.h"  // BT-149
#include "DeathGuard.h"  // owner decision 2026-12-09
#include "QuestEnderGonePolicy.h"
#include "BotAuction.h"  // design decision 0033
#include "BotCrafting.h"  // BT-776
#include "GearErrand.h"
#include "GearGapPolicy.h"
#include "SkillCraftPolicy.h"  // BT-776
#include "ProfessionTrainerPolicy.h"  // BT-778
#include "AuctionVisitPolicy.h"
#include "AuctionTripPolicy.h"
#include "AuctionFlightPolicy.h"
#include "QuestHandInFlightPolicy.h"
#include "DBCStores.h"
#include "DBCStructure.h"
#include "TravelMgr.h"
#include <algorithm>
#include <functional>
#include <map>
#include <queue>
#include <unordered_map>
#include <limits>
#include "NewRpgSpawnIndex.h"
#include <mutex>
#include "BotBreak.h"
#include "BotPvpTalents.h"  // BT-323
#include "BotTraining.h"
#include "CellImpl.h"
#include "ErrandPolicy.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "RoamPolicy.h"
#include "UseItemAction.h"

bool IsEventQuest(Quest const* quest);

namespace
{
// A participant in a town with an auction house in reach whose visit is allowed now; defined
// with the errand code below.
bool SoakAuctionVisitReady(PlayerbotAI* botAI, Player* bot);

struct AuctionSpawn
{
    AuctionTripPolicy::Spawn spot;
    uint32 entry;
    std::vector<int32> events;
};
std::vector<AuctionSpawn> auctionSpawns;
std::once_flag auctionSpawnsOnce;
void BuildAuctionSpawns()
{
    auto const events = RpgSpawnIndex::EventSpawns(sGameEventMgr->mGameEventCreatureGuids);
    for (auto const& row : sObjectMgr->GetAllCreatureData())
    {
        CreatureData const& data = row.second;
        CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(data.id);
        if (!data.dbData || data.phaseid || data.phaseGroup || !RpgSpawnIndex::OpenWorld(data.mapid) || !creature ||
            !((creature->npcflag | data.npcflag) & UNIT_NPC_FLAG_AUCTIONEER))
            continue;
        FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(creature->faction_A);
        if (!faction) continue;
        AuctionTripPolicy::House const house = (faction->ourMask & FACTION_MASK_ALLIANCE) ? AuctionTripPolicy::House::Alliance :
            (faction->ourMask & FACTION_MASK_HORDE) ? AuctionTripPolicy::House::Horde : AuctionTripPolicy::House::Neutral;
        if (house == AuctionTripPolicy::House::Neutral) continue;
        AuctionSpawn spawn{{data.mapid, data.posX, data.posY, data.posZ, house}, data.id, {}};
        auto const it = events.find(row.first);
        if (it != events.end()) spawn.events = it->second;
        auctionSpawns.push_back(std::move(spawn));
    }
}

// Below this distance a missing or incomplete path is short enough to mean the ender cannot be walked to.
constexpr float INCOMPLETE_TRUSTED_YARDS = 300.0f;

QuestHandInFlightPolicy::Decision SelectHandInFlight(Player* bot, QuestHandInPolicy::Trip const& trip,
                                                     TravelMgr::FlightMasterInfo const*& selected)
{
    using namespace QuestHandInFlightPolicy;
    float const distance = bot->GetExactDist2d(trip.ender.x, trip.ender.y);
    PathGenerator path(bot);
    bool const calculated = path.CalculatePath(trip.ender.x, trip.ender.y, trip.ender.z);
    uint32 const type = path.GetPathType();
    Walk walk = Walk::Unknown;
    if (calculated && !(type & (PATHFIND_SHORT | PATHFIND_NOT_USING_PATH)))
    {
        // An incomplete path is also what the path finder returns past its length limit or for an ender a few yards
        // off the mesh, so far away it says nothing: such a trip flies when it can and walks otherwise.
        // Far away the path finder's search also runs out (no path or incomplete) where the long walk's own route planner
        // still gets there: on 2026-12-07, 589 of 608 early give-ups were 300 yd or more away.
        if (type & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE))
            walk = distance <= INCOMPLETE_TRUSTED_YARDS ? Walk::Incomplete : Walk::Unknown;
        else if (type & PATHFIND_NORMAL) walk = Walk::Complete;
    }
    if (distance < sPlayerbotAIConfig->questHandInFlightMinDistance && walk != Walk::Incomplete)
        return Decide(true, true, distance, sPlayerbotAIConfig->questHandInFlightMinDistance,
                      sPlayerbotAIConfig->questHandInFlightMaxWalkToMaster, walk, bot->GetMoney(), {}, {});
    std::vector<Node> nodes;
    std::unordered_map<uint32, TravelMgr::FlightMasterInfo const*> masters;
    for (auto const& row : sTravelMgr.GetFlightMasters(bot->GetTeam()))
    {
        auto const& master = row.second;
        uint32 const id = master.taxiNodeId;
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(id);
        if (!node || node->map_id != bot->GetMapId() || !node->MountCreatureID[bot->GetTeam() == ALLIANCE ? 1 : 0] ||
            !bot->m_taxi.IsTaximaskNodeKnown(id) || master.pos.GetMapId() != bot->GetMapId()) continue;
        float const dist = bot->GetDistance(master.pos.GetPositionX(), master.pos.GetPositionY(), master.pos.GetPositionZ());
        auto const found = masters.find(id);
        if (found == masters.end() || dist < bot->GetDistance(found->second->pos.GetPositionX(), found->second->pos.GetPositionY(), found->second->pos.GetPositionZ()))
            masters[id] = &master;
    }
    for (uint32 id = 0; id < sTaxiNodesStore.GetNumRows(); ++id)
    {
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(id);
        if (!node || node->map_id != bot->GetMapId() || !node->MountCreatureID[bot->GetTeam() == ALLIANCE ? 1 : 0] ||
            !bot->m_taxi.IsTaximaskNodeKnown(id)) continue;
        auto const master = masters.find(id);
        float const approach = master == masters.end() ? -1.0f : bot->GetDistance(master->second->pos.GetPositionX(),
            master->second->pos.GetPositionY(), master->second->pos.GetPositionZ());
        float const dx = node->x - trip.ender.x, dy = node->y - trip.ender.y;
        nodes.push_back({id, approach, std::sqrt(dx * dx + dy * dy)});
    }
    std::vector<Edge> edges;
    for (uint32 i = 0; i < sTaxiPathStore.GetNumRows(); ++i)
    {
        TaxiPathEntry const* edge = sTaxiPathStore.LookupEntry(i);
        if (!edge) continue;
        uint32 pathId = 0, fare = 0;
        sObjectMgr->GetTaxiPath(edge->from, edge->to, pathId, fare);
        if (pathId) edges.push_back({edge->from, edge->to, fare});
    }
    Decision result = Decide(true, true, distance, sPlayerbotAIConfig->questHandInFlightMinDistance,
                             sPlayerbotAIConfig->questHandInFlightMaxWalkToMaster, walk, bot->GetMoney(), nodes, edges);
    if (result.action == QuestHandInFlightPolicy::Action::Fly) selected = masters[result.path.front()];
    return result;
}

bool StartAuctionFlight(Player* bot, NewRpgInfo& info, std::vector<AuctionTripPolicy::Spawn> const& candidates,
                        std::vector<AuctionSpawn const*> const& source, AuctionTripPolicy::House house)
{
    TravelMgr::FlightMasterInfo const* master = sTravelMgr.GetNearestFlightMasterInfo(bot);
    float const distance = master ? bot->GetDistance(master->pos.GetPositionX(), master->pos.GetPositionY(), master->pos.GetPositionZ()) : -1.0f;
    if (!AuctionFlightPolicy::Eligible(sPlayerbotAIConfig->auctionFlightTripEnable, true, false, distance)) return false;
    uint32 const from = master->taxiNodeId;
    auto usable = [&](uint32 id) {
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(id);
        return node && node->map_id == bot->GetMapId() && node->MountCreatureID[bot->GetTeam() == ALLIANCE ? 1 : 0] &&
               bot->m_taxi.IsTaximaskNodeKnown(id);
    };
    if (!usable(from)) { BotAuction::RecordTrip(BotAuction::TripResult::FlightNoKnownPath); return false; }

    // Cheapest route through known, faction-usable nodes on this map. Use full fares, without assuming discounts.
    using Step = std::pair<uint64, uint32>;
    std::priority_queue<Step, std::vector<Step>, std::greater<Step>> pending;
    std::unordered_map<uint32, uint64> costs;
    std::unordered_map<uint32, uint32> parent;
    costs[from] = 0;
    pending.push({0, from});
    uint32 destination = 0;
    int auctioneer = -1;
    while (!pending.empty())
    {
        auto const [cost, nodeId] = pending.top(); pending.pop();
        if (cost != costs[nodeId]) continue;
        TaxiNodesEntry const* node = sTaxiNodesStore.LookupEntry(nodeId);
        int const pick = AuctionFlightPolicy::Auctioneer(candidates, node->map_id, node->x, node->y, node->z, house);
        if (nodeId != from && pick >= 0) { destination = nodeId; auctioneer = pick; break; }
        for (uint32 i = 0; i < sTaxiPathStore.GetNumRows(); ++i)
        {
            TaxiPathEntry const* edge = sTaxiPathStore.LookupEntry(i);
            if (!edge || edge->from != nodeId || !usable(edge->to)) continue;
            uint32 pathId = 0, fare = 0;
            sObjectMgr->GetTaxiPath(nodeId, edge->to, pathId, fare);
            if (!pathId || !fare) continue;
            uint64 const next = cost + fare;
            auto const found = costs.find(edge->to);
            if (found != costs.end() && found->second <= next) continue;
            costs[edge->to] = next;
            parent[edge->to] = nodeId;
            pending.push({next, edge->to});
        }
    }
    if (!destination) { BotAuction::RecordTrip(BotAuction::TripResult::FlightNoKnownPath); return false; }
    if (costs[destination] > bot->GetMoney()) { BotAuction::RecordTrip(BotAuction::TripResult::FlightNoMoney); return false; }
    uint32 const now = getMSTime();
    if (!BotAuction::AcquireFlightTrip(bot->GetGUIDLow(), now, sPlayerbotAIConfig->auctionFlightTripMaxConcurrent))
    { BotAuction::RecordTrip(BotAuction::TripResult::FlightCapReached); return false; }
    std::vector<uint32> path;
    for (uint32 node = destination; node != from; node = parent[node]) path.push_back(node);
    path.push_back(from);
    std::reverse(path.begin(), path.end());
    auto const& chosen = *source[auctioneer];
    CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(chosen.entry);
    info.auctionTripDest = WorldPosition(chosen.spot.map, chosen.spot.x, chosen.spot.y, chosen.spot.z, 0.0f);
    info.ChangeToTravelFlight(master->templateEntry, master->pos, std::move(path));
    info.auctionTripActive = true;
    info.auctionTripFlight = true;
    info.auctionFlightStartMs = now;
    BotAuction::RecordTrip(BotAuction::TripResult::FlightStarted);
    SF_LOG_INFO("playerbots", "[AUCTION] flight trip %s %u -> %u for %s (%llu)", bot->GetName().c_str(), from,
                destination, creature ? creature->Name.c_str() : "?", (unsigned long long)costs[destination]);
    return true;
}

bool StartAuctionTrip(PlayerbotAI* ai, Player* bot)
{
    NewRpgInfo& info = ai->GetRpgInfo();
    BotAuction::TripResult rejection = BotAuction::TripResult::Other;
    if (!BotAuction::SoakVisitDue(ai, bot, &rejection))
    { BotAuction::RecordTrip(rejection); return false; }
    if (!AuctionTripPolicy::Due(true, info.auctionTripFinished, getMSTimeDiff(info.lastAuctionTripMs, getMSTime()),
                                sPlayerbotAIConfig->auctionTripCooldownMinutes))
    { BotAuction::RecordTrip(BotAuction::TripResult::Cooldown); return false; }
    std::call_once(auctionSpawnsOnce, BuildAuctionSpawns);
    auto const active = QuestHubSearch::ActiveEventsSnapshot();
    std::vector<AuctionTripPolicy::Spawn> candidates;
    std::vector<AuctionSpawn const*> source;
    for (auto const& spawn : auctionSpawns)
        if (QuestHubSearch::EventSpawnShown(spawn.events, active))
        { candidates.push_back(spawn.spot); source.push_back(&spawn); }
    auto const house = bot->GetTeam() == ALLIANCE ? AuctionTripPolicy::House::Alliance : AuctionTripPolicy::House::Horde;
    int const pick = AuctionTripPolicy::Nearest(candidates, bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
                                               bot->GetPositionZ(), house, float(sPlayerbotAIConfig->auctionTripMaxYards));
    if (pick < 0)
    {
        BotAuction::RecordTrip(BotAuction::TripResult::NoAuctioneer);
        return StartAuctionFlight(bot, info, candidates, source, house);
    }
    auto const& chosen = *source[pick];
    CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(chosen.entry);
    WorldPosition const dest(chosen.spot.map, chosen.spot.x, chosen.spot.y, chosen.spot.z, 0.0f);
    info.ChangeToGoCamp(dest);
    info.auctionTripDest = dest;
    info.auctionTripActive = true;
    SF_LOG_INFO("playerbots", "[AUCTION] trip %s -> %s (%.0f yd)", bot->GetName().c_str(),
                creature ? creature->Name.c_str() : "?", bot->GetExactDist(&dest));
    return true;
}

}  // namespace

// #134 (flying bots): grind cells keep their z rounded to 50 yd (TravelMgr grind cells). A flying bot flies
// straight to that z and can end up under the terrain, where every later path fails and it freezes. So a
// flyer aims at the ground below the cell once it is within path range, and its arrival is measured in 2D.
// Latent upstream bug (AC has it too); fixed identically on both cores so 1:1 runs stay comparable.
static WorldPosition GrindMoveTarget(Player* bot, WorldPosition const& cell, float pathDis)
{
    if (!bot->IsFlying() || bot->GetExactDist2d(cell.GetPositionX(), cell.GetPositionY()) > pathDis)
        return cell;
    float const ground = BotGetMapHeight(bot, cell.GetPositionX(), cell.GetPositionY(), cell.GetPositionZ() + 25.0f, true, 50.0f);
    if (ground <= INVALID_HEIGHT)
        return cell;
    return WorldPosition(cell.GetMapId(), cell.GetPositionX(), cell.GetPositionY(), ground, cell.GetOrientation());
}

static float GrindArrivalDist(Player* bot, WorldPosition const& cell)
{
    return bot->IsFlying() ? bot->GetExactDist2d(cell.GetPositionX(), cell.GetPositionY()) : bot->GetExactDist(&cell);
}

// MoP keeps quest progress per QuestObjective, but quest_poi.ObjectiveIndex keeps the 3.3.5 layout that AC's
// GetQuestPOIPosAndObjectiveIdx uses: creature/GO objectives are slots 0-3 and item objectives are
// QUEST_OBJECTIVES_COUNT (4) + item slot. StorageIndex counts within each type (a kill and an item objective can
// both be 0), so item objectives map to 4 + StorageIndex. Without this no item-objective POI ever matched and bots
// dropped every collect-item quest right after accepting it.
static int32 LegacyPoiIndex(QuestObjective const& objective)
{
    return objective.Type == QUEST_OBJECTIVE_ITEM ? 4 + int32(objective.Index) : int32(objective.Index);
}

// #536: AC Ai/World/Rpg/Action/NewRpgAction.cpp:58-260 ("rpg status" / "rpg do quest" chat commands), 1:1.
// 5.4.8 diffs: botAI->rpgInfo -> GetRpgInfo(); sPlayerbotAIConfig. -> ->; bot->Whisper takes (text, lang, receiver).
void TellRpgStatusAction::WhisperStatusChange(Player* owner, std::string const& statusName)
{
    std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
        RPG_STATUS_CHANGED_KEY, RPG_STATUS_CHANGED_DEFAULT,
        {{"%status", statusName}});
    bot->Whisper(msg, Language(LANG_UNIVERSAL), owner->GetGUID());
}

bool TellRpgStatusAction::Execute(Event event)
{
    Player* owner = event.getOwner();
    if (!owner)
        return false;

    std::string const text = event.getParam();
    if (text.empty())
    {
        std::string out = botAI->GetRpgInfo().ToString();
        bot->Whisper(out, Language(LANG_UNIVERSAL), owner->GetGUID());
        return true;
    }

    Player* master = botAI->GetMaster();
    bool isMaster = master && master->GetGUID() == owner->GetGUID();
    bool isGM = owner->GetSession() && owner->GetSession()->GetSecurity() >= AccountTypes::SEC_GAMEMASTER;
    if (!isMaster && !isGM)
    {
        std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "rpg_debug_permission_error",
            "Only your master or a GM can change my rpg status.", {});
        bot->Whisper(msg, Language(LANG_UNIVERSAL), owner->GetGUID());
        return false;
    }

    std::string name = text;
    uint32 questId = 0;
    static std::string const doQuestPrefix = "do quest ";
    size_t doQuestPos = text.find(doQuestPrefix);
    if (doQuestPos != std::string::npos)
    {
        name = "do quest";
        std::string idStr = text.substr(doQuestPos + doQuestPrefix.length());
        try
        {
            questId = static_cast<uint32>(std::stoul(idStr));
        }
        catch (std::exception const&)
        {
            questId = 0;
        }
    }

    NewRpgStatus status = NewRpgInfo::StatusFromString(name);
    NewRpgInfo& info = botAI->GetRpgInfo();

    if (status == RPG_IDLE)
    {
        info.ChangeToIdle();
        WhisperStatusChange(owner, "IDLE");
        return true;
    }
    else if (status == RPG_REST)
    {
        info.ChangeToRest();
        bot->SetStandState(UNIT_STAND_STATE_SIT);
        WhisperStatusChange(owner, "REST");
        return true;
    }
    else if (status == RPG_WANDER_RANDOM)
    {
        info.ChangeToWanderRandom();
        WhisperStatusChange(owner, "WANDER_RANDOM");
        return true;
    }
    else if (status == RPG_WANDER_NPC)
    {
        info.ChangeToWanderNpc();
        WhisperStatusChange(owner, "WANDER_NPC");
        return true;
    }
    else if (status == RPG_GO_GRIND)
    {
        WorldPosition pos = SelectRandomGrindPos(bot);
        if (pos == WorldPosition())
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_no_grind_pos_error", "No grind position available.", {});
            bot->Whisper(msg, Language(LANG_UNIVERSAL), owner->GetGUID());
            return false;
        }
        info.ChangeToGoGrind(pos);
        WhisperStatusChange(owner, "GO_GRIND");
        return true;
    }
    else if (status == RPG_GO_CAMP)
    {
        WorldPosition pos = SelectRandomCampPos(bot);
        if (pos == WorldPosition())
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_no_camp_pos_error", "No camp position available.", {});
            bot->Whisper(msg, Language(LANG_UNIVERSAL), owner->GetGUID());
            return false;
        }
        info.ChangeToGoCamp(pos);
        WhisperStatusChange(owner, "GO_CAMP");
        return true;
    }
    else if (status == RPG_TRAVEL_FLIGHT)
    {
        uint32 flightMasterEntry = 0;
        WorldPosition flightMasterPos;
        std::vector<uint32> path;
        if (!SelectRandomFlightTaxiNode(flightMasterEntry, flightMasterPos, path))
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_no_flight_path_error", "No flight path available.", {});
            bot->Whisper(msg, Language(LANG_UNIVERSAL), owner->GetGUID());
            return false;
        }
        info.ChangeToTravelFlight(flightMasterEntry, flightMasterPos, std::move(path));
        WhisperStatusChange(owner, "TRAVEL_FLIGHT");
        return true;
    }
    else if (status == RPG_OUTDOOR_PVP)
    {
        info.ChangeToOutdoorPvp();
        WhisperStatusChange(owner, "OUTDOOR_PVP");
        return true;
    }
    else if (status == RPG_DO_GATHER)
    {
        if (!botAI->HasSkill(SKILL_HERBALISM) && !botAI->HasSkill(SKILL_MINING))
        {
            bot->Whisper("I have neither Herbalism nor Mining, so I can't gather.", Language(LANG_UNIVERSAL), owner->GetGUID());
            return false;
        }
        info.ChangeToDoGather();
        WhisperStatusChange(owner, "DO_GATHER");
        return true;
    }
    else if (status == RPG_DUEL_SPOT)  // #201 (#612), as on the AC test tree (NewRpgAction.cpp:185-196)
    {
        int32 spotIdx = sDuelSpotMgr->SelectSpotFor(bot);
        if (spotIdx < 0)
        {
            bot->Whisper("No duel spot available.", Language(LANG_UNIVERSAL), owner->GetGUID());
            return false;
        }
        info.ChangeToDuelSpot(static_cast<uint32>(spotIdx));
        WhisperStatusChange(owner, "DUEL_SPOT");
        return true;
    }
    else if (status == RPG_DO_QUEST)
    {
        if (!questId)
        {
            for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            {
                uint32 qid = bot->GetQuestSlotQuestId(slot);
                if (!qid)
                    continue;
                std::vector<POIInfo> poi;
                if (GetQuestPOIPosAndObjectiveIdx(qid, poi, true))
                {
                    questId = qid;
                    break;
                }
            }
        }
        if (!questId)
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_no_quest_error", "No quest available; use 'do quest <id>'.", {});
            bot->Whisper(msg, Language(LANG_UNIVERSAL), owner->GetGUID());
            return false;
        }
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        QuestStatus questStatus = bot->GetQuestStatus(questId);
        if (!quest || (questStatus != QUEST_STATUS_INCOMPLETE && questStatus != QUEST_STATUS_COMPLETE))
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_invalid_quest_error", "Invalid quest %quest_id",
                {{"%quest_id", std::to_string(questId)}});
            bot->Whisper(msg, Language(LANG_UNIVERSAL), owner->GetGUID());
            return false;
        }
        info.ChangeToDoQuest(questId, quest);
        WhisperStatusChange(owner, "DO_QUEST " + std::to_string(questId));
        return true;
    }

    std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
        "rpg_unknown_status_error",
        "Unknown rpg status. Options: idle, rest, wander random, wander npc, "
        "go grind, go camp, do quest [<id>], travel flight, outdoor pvp.", {});
    bot->Whisper(msg, Language(LANG_UNIVERSAL), owner->GetGUID());
    return false;
}

bool StartRpgDoQuestAction::Execute(Event event)
{
    Player* owner = event.getOwner();
    if (!owner)
        return false;

    std::string const text = event.getParam();
    PlayerbotChatHandler ch(owner);
    uint32 questId = ch.extractQuestId(text);
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (quest)
    {
        botAI->GetRpgInfo().ChangeToDoQuest(questId, quest);
        bot->Whisper("Start to do quest " + std::to_string(questId), Language(LANG_UNIVERSAL), owner->GetGUID());
        return true;
    }
    bot->Whisper("Invalid quest " + text, Language(LANG_UNIVERSAL), owner->GetGUID());
    return false;
}

// Owner decision 2026-12-09 (Manager/DeathGuard.h). A death loop first: the quest the bot kept dying on is dropped and
// held for a day, its zone avoided for a while, and the bot goes to a camp. Then Resurrection Sickness: work that means
// fighting (grinding, quest objectives, wandering into mobs, outdoor PvP, duel spots, gathering) gives way to a town
// errand. A hand-in trip goes on (no fight at an ender). True when the status was changed.
bool NewRpgStatusUpdateAction::DeathGuardStep(NewRpgStatus status)
{
    NewRpgInfo& info = botAI->GetRpgInfo();
    DeathGuardPolicy::Death loop;
    if (bot->IsAlive() && DeathGuard::TakeLoop(bot, loop))
    {
        bool const dropped = loop.quest && DropQuest(loop.quest, false);
        if (dropped)
            botAI->GetQuestRetries()[loop.quest].goneAtMs = QuestEnderGonePolicy::GoneStamp(getMSTime());
        DeathGuard::Avoid(bot, loop.zone);
        SF_LOG_INFO("playerbots", "[DEATHGUARD] %s death loop zone=%u quest=%u: %s, zone avoided %u min",
                    bot->GetName().c_str(), loop.zone, loop.quest, dropped ? "quest dropped" : "no quest dropped",
                    sPlayerbotAIConfig->deathGuardAvoidMinutes);
        // TODO(death loop, group option): a same-quest bot nearby could be invited here once bot-to-bot quest groups exist.
        WorldPosition const camp = SelectRandomCampPos(bot);
        if (camp != WorldPosition())
            info.ChangeToGoCamp(camp);
        else
            info.ChangeToIdle();
        return true;
    }

    if (!DeathGuard::Sick(bot) || bot->IsInCombat())
        return false;
    bool const handIn = status == RPG_DO_QUEST && botAI->GetHandInTrip().active;
    bool const fights = status == RPG_GO_GRIND || status == RPG_WANDER_RANDOM || status == RPG_OUTDOOR_PVP ||
                        status == RPG_DUEL_SPOT || status == RPG_DO_GATHER || (status == RPG_DO_QUEST && !handIn);
    if (!fights)
        return false;
    // Near a repairer or vendor: the NPCs around are the errand. Otherwise the nearest camp hub; with none, rest in place
    // until the sickness ends rather than roam.
    bool const nearby = BotRepair::FindNearbyRepairer(botAI, bot) || BotSale::FindNearbyVendor(botAI, bot);
    WorldPosition const camp = nearby ? WorldPosition() : SelectRandomCampPos(bot);
    char const* errand = nearby ? "wanders to the NPCs around" : camp != WorldPosition() ? "goes to a camp" : "rests";
    if (nearby)
        info.ChangeToWanderNpc();
    else if (camp != WorldPosition())
        info.ChangeToGoCamp(camp);
    else
        info.ChangeToRest(60 * 1000);
    SF_LOG_INFO("playerbots", "[DEATHGUARD] %s sick: leaves status %u, %s", bot->GetName().c_str(), uint32(status), errand);
    return true;
}

bool NewRpgStatusUpdateAction::Execute(Event /*event*/)
{
    NewRpgInfo& info = botAI->GetRpgInfo();
    // #201 (#615): a seeded bot is handed to RPG_DUEL_SPOT first, before the scenario lock (SPEC 2).
    {
        uint32 pendingSpot = 0;
        if (sDuelSpotMgr->TakePending(bot->GetGUID(), pendingSpot))
        {
            info.ChangeToDuelSpot(pendingSpot, true);
            return true;
        }
    }
    if (info.auctionTripActive && info.auctionTripFlight && getMSTimeDiff(info.auctionFlightStartMs, getMSTime()) >= 20 * 60 * 1000)
        EndAuctionTrip("abandoned: flight timeout");
    // .botscenario pins the status it set until the scenario arrives or times out.
    if (BotScenario::IsStatusLocked(bot))
        return false;
    NewRpgStatus status = info.GetStatus();
    if (DeathGuardStep(status))
        return true;
    // Run during ordinary roaming as well as idle, without interrupting quest work or travel.
    if (status == RPG_IDLE || status == RPG_GO_GRIND || status == RPG_WANDER_RANDOM)
        CheckQuestBacklog();
    QuestHandInPolicy::Trip& handInFlight = botAI->GetHandInTrip();
    if (handInFlight.active && handInFlight.flightActive)
    {
        QuestHandInPolicy::Resume(handInFlight, botAI->GetQuestClockMs());
        if (status != RPG_TRAVEL_FLIGHT && !bot->IsInFlight() && !bot->IsBeingTeleported())
        {
            HandInFlightFallback("flight interrupted");
            return true;
        }
    }
    auto const* auctionCamp = std::get_if<NewRpgInfo::GoCamp>(&info.data);
    if (info.auctionTripActive && (info.auctionTripFlight ? status != RPG_TRAVEL_FLIGHT :
                                  (!auctionCamp || auctionCamp->pos != info.auctionTripDest)))
        EndAuctionTrip("abandoned: status changed");

    // BT-254 (ported from mod-playerbots' "move stuck" trigger, with a player's recovery instead of its reset): a bot
    // whose status wants it moving and that stood within 5 yd for 3 minutes out of combat steps aside and picks a new task.
    // The 3 minutes are active time (BT-230 clock): a bot on the activity rotation stands still between its windows by
    // design, and the wall clock flagged 42 of them in the first 20 minutes after build 4 (BT-257).
    {
        if (info.stillWatchSerial != info.serial)
        {
            info.stillWatch = RoamPolicy::StillWatch{};
            info.stillWatchSerial = info.serial;
        }
        bool const wantsToMove = status == RPG_GO_GRIND || status == RPG_GO_CAMP || status == RPG_WANDER_RANDOM ||
                                 status == RPG_DO_QUEST || status == RPG_DO_GATHER;
        bool const watching = wantsToMove && bot->IsAlive() && !bot->IsInCombat() && bot->IsStandState() &&
                              !bot->IsInFlight() && !bot->GetTransport() && !bot->GetVehicle() &&
                              !BotBreak::IsOnBreak(bot->GetGUIDLow()) && !RoamTransport::HoldsForTransportLeg(bot) &&
                              !bot->IsNonMeleeSpellCasted(false);
        if (RoamPolicy::StillTooLong(info.stillWatch, watching, bot->GetPositionX(), bot->GetPositionY(),
                                     bot->GetPositionZ(), botAI->GetQuestClockMs()))
        {
            std::string statusName = info.ToString().substr(8);
            statusName = statusName.substr(0, statusName.find('\n'));
            // BT-381: on a quest the work is written to the retry book first (its log line names the quest), so the
            // new pick does not walk back to the same spot: Ocassa stood at one ledge ten times in four hours.
            auto const& handIn = botAI->GetHandInTrip();
            auto const& fetch = botAI->GetItemFetch();
            auto const& interact = botAI->GetInteractTrip();
            auto const* questWork = std::get_if<NewRpgInfo::DoQuest>(&info.data);
            char const* kind = handIn.active ? "hand-in" : fetch.active ? "item-fetch" :
                               interact.active ? "interaction" : questWork && questWork->exploreTrigger ? "explore" :
                               questWork ? "objective" : "none";
            bool const interactionWait = interact.active && interact.lastActMs &&
                                         uint32(botAI->GetQuestClockMs() - interact.lastActMs) < QuestInteractPolicy::ACT_GAP_MS;
            char const* phase = handIn.active ? (handIn.arrivedMs ? "arrival-wait" : "travel") :
                                fetch.active ? (fetch.spotMs ? "work" : "travel") :
                                interact.active ? (interactionWait ? "interaction-wait" : interact.spotMs ? "act" : "travel") :
                                questWork && questWork->exploreTrigger && questWork->exploreArrivedMs ? "arrival-wait" : "travel";
            bool const handInWait = handIn.active && handIn.arrivedMs;
            WorldPosition const dest = handIn.active ? WorldPosition(handIn.ender.map, handIn.ender.x, handIn.ender.y, handIn.ender.z) :
                                       fetch.active ? WorldPosition(fetch.spot.map, fetch.spot.x, fetch.spot.y, fetch.spot.z) :
                                       interact.active ? WorldPosition(interact.spot.map, interact.spot.x, interact.spot.y, interact.spot.z) :
                                       questWork && !questWork->exploreTrigger ? questWork->pos : info.moveFarPos;
            // BT-892: the goal the loop guard books for this stand-still: the destination of the running work, never
            // a wait the work itself asked for (at the ender, between two interactions), and none for the statuses
            // without a destination of their own (wander, gather: moveFarPos is left over from an older status).
            auto const* camp = std::get_if<NewRpgInfo::GoCamp>(&info.data);
            auto const* grind = std::get_if<NewRpgInfo::GoGrind>(&info.data);
            WorldPosition const guardGoal = handInWait || interactionWait ? WorldPosition() :
                                            handIn.active || fetch.active || interact.active ? dest :
                                            questWork && !questWork->exploreTrigger ? questWork->pos :
                                            camp ? camp->pos : grind ? grind->pos : WorldPosition();
            bool const guarded = LoopGuardWatches(guardGoal);
            std::string const diagnostics = QuestTripDiagnostics(dest);
            bool const dead = !bot->IsAlive(), combat = bot->IsInCombat(), standing = bot->IsStandState();
            bool const flight = bot->IsInFlight(), transport = bot->GetTransport(), vehicle = bot->GetVehicle();
            bool const onBreak = BotBreak::IsOnBreak(bot->GetGUIDLow());
            bool const held = RoamTransport::HoldsForTransportLeg(bot), casting = bot->IsNonMeleeSpellCasted(false);
            bool const grouped = bot->GetGroup();
            uint32 const questId = status == RPG_DO_QUEST ? FailQuestWorkStoodStill() : 0;
            std::string const questNote = questId ? " quest " + std::to_string(questId) : std::string();
            // BT-892: standing still toward a destination is a failed walk. The loop guard holds that destination near
            // this spot and the bot pauses here (30 s to 2 min), then picks other work; the second time from this spot
            // within an hour it is stuck here and gets the unseen teleport or the step aside instead (BT-897). Whether an
            // auction trip was running is read first: it never teleports (bots reach the auction house by their own
            // flight paths). The guard ends the trips itself; its line comes before the [STUCK] line.
            bool const auctionTrip = info.auctionTripActive;
            bool const tripped = guarded && LoopGuardNote(LoopGuardPolicy::Kind::StoodStill, guardGoal,
                                                          RoamPolicy::STILL_MS, kind, auctionTrip);
            SF_LOG_INFO("playerbots", "[STUCK] %s stood still %u s on %s%s at (%.1f,%.1f,%.1f) map %u, %s%s wants_move=%u dead=%u combat=%u standing=%u flight=%u transport=%u vehicle=%u break=%u held_transport=%u casting=%u work=%s phase=%s group=%u interaction_wait=%u handin_wait=%u",
                        bot->GetName().c_str(), RoamPolicy::STILL_MS / IN_MILLISECONDS, statusName.c_str(),
                        questNote.c_str(),
                        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId(),
                        tripped ? "hands over to the loop guard and picks a new task" : "steps aside and picks a new task",
                        diagnostics.c_str(), unsigned(wantsToMove), unsigned(dead), unsigned(combat), unsigned(standing), unsigned(flight),
                        unsigned(transport), unsigned(vehicle), unsigned(onBreak), unsigned(held), unsigned(casting),
                        kind, phase, unsigned(grouped),
                        unsigned(interactionWait), unsigned(handInWait));
            if (tripped)
                return true;
            if (info.auctionTripActive) EndAuctionTrip("abandoned: stood still");
            bot->StopMoving();
            bot->GetMotionMaster()->Clear();
            AI_VALUE(LastMovement&, "last movement").clear();
            WorldPosition const here(bot);
            info.ChangeToIdle();
            PatrolNear(here, 20.0f);
            return true;
        }
    }
    switch (status)
    {
        case RPG_IDLE:
        {
            // #BT-015: worn gear and no repair NPC in sight: the next trip is to a camp hub, where repairers stand;
            // the "repair" strategy's trigger takes the bot to one when it sees it
            // BT-149: the same trip when the bags are full or the food or drink is low (BT-178) and no vendor is in
            // sight; vendors stand at camps too ("sell trip" strategy takes the bot to one it sees)
            bool const needService = BotRepair::NeedsRepair(bot) || BotSale::TripWanted(botAI, bot);
            bool const repairCooldown = info.lastRepairTripMs && GetMSTimeDiffToNow(info.lastRepairTripMs) <= repairTripCooldown;
            bool const participant = needService && sPlayerbotAIConfig->auctionEnable && BotAuction::Participates(bot);
            if (participant) BotAuction::RecordTrip(BotAuction::TripResult::Attempt);
            if (participant && repairCooldown) BotAuction::RecordTrip(BotAuction::TripResult::Cooldown);
            if (needService && !repairCooldown)
            {
                bool const nearby = BotRepair::FindNearbyRepairer(botAI, bot) || BotSale::FindNearbyVendor(botAI, bot);
                if (nearby && participant) BotAuction::RecordTrip(BotAuction::TripResult::NearbyService);
                if (!nearby && participant && StartAuctionTrip(botAI, bot))
                {
                    info.lastRepairTripMs = getMSTime();
                    return true;
                }
                WorldPosition const camp = nearby ? WorldPosition() : SelectRandomCampPos(bot);
                if (camp != WorldPosition())
                {
                    info.lastRepairTripMs = getMSTime();
                    info.ChangeToGoCamp(camp);
                    return true;
                }
            }

            // BT-210: a completed quest whose ender is far away comes before any new pick (new quests included).
            if (StartQuestHandInTrip())
                return true;

            // The soak bots are few and the odds of an errand at the auction house are small (an idle draw, a town, a
            // third of the idle errands): a participant in a town with an auctioneer goes there when its visit is due.
            if (SoakAuctionVisitReady(botAI, bot))
            {
                SF_LOG_INFO("playerbots", "[AUCTION] %s stands in a town with an auction house and its visit is due, goes there",
                            bot->GetName().c_str());
                info.ChangeToWanderNpc();
                return true;
            }

            // With flight trips on, a due auction visit is a trip of its own, not only a side effect of a repair or
            // sale need (the walk when the auction house is near, otherwise a flight on the bot's own known paths).
            if (!needService && sPlayerbotAIConfig->auctionFlightTripEnable && sPlayerbotAIConfig->auctionEnable &&
                BotAuction::Participates(bot) && BotAuction::SoakVisitDue(botAI, bot))
            {
                BotAuction::RecordTrip(BotAuction::TripResult::Attempt);
                if (StartAuctionTrip(botAI, bot))
                    return true;
            }

            // Owner decision 2026-12-09: a sick bot stays with the town errands until the sickness is gone.
            if (DeathGuard::Sick(bot))
                return RandomChangeStatus({RPG_WANDER_NPC, RPG_REST});
            return RandomChangeStatus({RPG_GO_CAMP, RPG_GO_GRIND, RPG_WANDER_RANDOM, RPG_WANDER_NPC, RPG_DO_QUEST,
                                       RPG_TRAVEL_FLIGHT, RPG_REST, RPG_OUTDOOR_PVP, RPG_DUEL_SPOT, RPG_DO_GATHER});
        }

        case RPG_GO_GRIND:
        {
            auto* data = std::get_if<NewRpgInfo::GoGrind>(&info.data);
            if (!data)
                return false;
            // GO_GRIND -> WANDER_RANDOM
            if (GrindArrivalDist(bot, data->pos) < 10.0f)
            {
                info.ChangeToWanderRandom();
                return true;
            }
            break;
        }
        case RPG_GO_CAMP:
        {
            auto* data = std::get_if<NewRpgInfo::GoCamp>(&info.data);
            if (!data)
                return false;
            // GO_CAMP -> WANDER_NPC
            if (bot->GetMapId() == data->pos.GetMapId() && bot->GetExactDist(&data->pos) < 10.0f)
            {
                if (info.auctionTripActive)
                {
                    EndAuctionTrip("arrived");
                    info.lastForcedAuctionMs = 0;
                }
                info.ChangeToWanderNpc();
                return true;
            }
            break;
        }
        case RPG_WANDER_RANDOM:
        {
            // WANDER_RANDOM -> IDLE (BT-371: durations of these statuses are minutes of play)
            uint32 const activeMs = info.StatusActiveMs(botAI->GetQuestClockMs());
            if (activeMs > uint32(statusWanderRandomDuration))
            {
                info.ChangeToIdle();
                return true;
            }
            // BT-252: no experience for two minutes means nothing to fight here; a new pick gives the bot a real task.
            auto* wander = std::get_if<NewRpgInfo::WanderRandom>(&info.data);
            if (wander && wander->anchor != WorldPosition() && bot->getLevel() < sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL) &&
                RoamPolicy::WanderHasNoWork(activeMs,
                                            bot->getLevel() != wander->startLevel ||
                                                bot->GetUInt32Value(PLAYER_FIELD_XP) != wander->startXp))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_WANDER_NPC:
        {
            // BT-778 and BT-811: a bot on its walk to a trainer or a town keeps the status for the walk's time.
            auto const* walk = std::get_if<NewRpgInfo::WanderNpc>(&info.data);
            int32 const wanderDuration = walk && walk->farActive ? int32(ProfessionTrainerPolicy::FAR_STATUS_MS) : statusWanderNpcDuration;
            if (info.HasStatusPersistedActive(wanderDuration, botAI->GetQuestClockMs()))
            {
                auto const* errandData = std::get_if<NewRpgInfo::WanderNpc>(&info.data);
                bool const unreached = errandData && !errandData->npcOrGo.IsEmpty() && !errandData->lastReach &&
                                       ErrandPolicy::Errand(errandData->errand) != ErrandPolicy::Errand::None;
                bool const auctionErrand =
                    unreached && ErrandPolicy::Errand(errandData->errand) == ErrandPolicy::Errand::Auction;
                WorldObject const* target = unreached ? ObjectAccessor::GetWorldObject(*bot, errandData->npcOrGo) : nullptr;
                if (auctionErrand)
                    SF_LOG_INFO("playerbots", "[AUCTION] errand %s gives up the auctioneer: not reached in %u s, %.0f yd left at (%.1f,%.1f,%.1f) map %u moving=%u",
                                bot->GetName().c_str(), uint32(statusWanderNpcDuration / IN_MILLISECONDS),
                                target ? bot->GetExactDist(target) : -1.0f, bot->GetPositionX(), bot->GetPositionY(),
                                bot->GetPositionZ(), bot->GetMapId(), unsigned(bot->isMoving()));
                // BT-925 (build 80: Koyith gave up the Undercity auctioneer 21 yd away 18 times in 15 hours from a pocket
                // of the navmesh, and its visit was due again a few minutes after each give-up). A town errand whose NPC
                // or object the bot did not reach while standing still goes to the loop guard: the target is held near
                // this spot (the errand search skips it, a due auction visit waits) and the bot pauses or recovers. An
                // auction errand never takes the stuck teleport (owner rule), so it is passed as an auction trip.
                // Reviews of builds 81 and 82: an errand at least 30 s old, a bot that is not seated (eating or drinking),
                // recovering or on a break, and either stands beyond interaction range or got no nearer over the last
                // window of its walk.
                Object* reach = target ? ObjectAccessor::GetWorldObject(*bot, errandData->npcOrGo) : nullptr;
                if (target && target->GetMapId() == bot->GetMapId() &&
                    LoopGuardPolicy::ErrandUnreached(
                        LoopGuardPolicy::ErrandOldEnough(errandData->stretch, botAI->GetQuestClockMs()),
                        errandData->stretch.stalled, !reach || !IsWithinInteractionDist(reach), bot->isMoving(), bot->IsSitState(),
                        FoodRecovery::HoldPosition(botAI, bot), BotBreak::IsOnBreak(bot->GetGUIDLow())) &&
                    LoopGuardNote(LoopGuardPolicy::Kind::ErrandUnreached, WorldPosition(target),
                                  uint32(statusWanderNpcDuration), auctionErrand ? "auction-errand" : "errand",
                                  auctionErrand))
                    return true;
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_DO_QUEST:
        {
            // DO_QUEST -> IDLE
            if (info.HasStatusPersistedActive(statusDoQuestDuration, botAI->GetQuestClockMs()))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_TRAVEL_FLIGHT:
        {
            auto* data = std::get_if<NewRpgInfo::TravelFlight>(&info.data);
            if (!data)
                return false;

            if (data->inFlight && !bot->IsInFlight() && !bot->IsBeingTeleported() && (!(info.auctionTripFlight || botAI->GetHandInTrip().flightActive) || bot->m_taxi.empty()))
            {
                QuestHandInPolicy::Trip& handIn = botAI->GetHandInTrip();
                if (handIn.active && handIn.flightActive)
                {
                    TaxiNodesEntry const* destination = data->path.empty() ? nullptr : sTaxiNodesStore.LookupEntry(data->path.back());
                    if (!destination || destination->map_id != bot->GetMapId() ||
                        bot->GetExactDist(destination->x, destination->y, destination->z) > 100.0f)
                    {
                        HandInFlightFallback("flight did not reach destination");
                        return true;
                    }
                    handIn.flightActive = false;
                    SF_LOG_INFO("playerbots", "[QUEST] %s landed, resumes the hand-in, quest %u", bot->GetName().c_str(), handIn.questId);
                    Quest const* quest = sObjectMgr->GetQuestTemplate(handIn.questId);
                    if (quest) info.ChangeToDoQuest(handIn.questId, quest);
                    else info.ChangeToIdle();
                    return true;
                }
                // Flight slots cover the taxi leg; the existing walking trip owns the final leg.
                if (info.auctionTripActive && info.auctionTripFlight)
                {
                    if (bot->GetMapId() != info.auctionTripDest.GetMapId() || bot->GetExactDist(&info.auctionTripDest) > 360.0f)
                    {
                        EndAuctionTrip("abandoned: flight did not reach destination");
                        info.ChangeToIdle();
                        return true;
                    }
                    BotAuction::ReleaseFlightTrip(bot->GetGUIDLow());
                    info.auctionTripFlight = false;
                    BotAuction::RecordTrip(BotAuction::TripResult::FlightLanded);
                    info.ChangeToGoCamp(info.auctionTripDest);
                    return true;
                }
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_REST:
        {
            // REST -> IDLE. BT-892: the loop guard's pause is wall time (30 s to 2 min), the owner watches the clock.
            auto const* rest = std::get_if<NewRpgInfo::Rest>(&info.data);
            if (rest && rest->durationMs ? info.HasStatusPersisted(rest->durationMs)
                                         : info.HasStatusPersistedActive(statusRestDuration, botAI->GetQuestClockMs()))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_OUTDOOR_PVP:
        {
            if (info.HasStatusPersisted(statusOutDoorPvPDuration))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_DO_GATHER:
        {
            // DO_GATHER -> IDLE (AC NewRpgAction.cpp)
            if (info.HasStatusPersistedActive(statusDoGatherDuration, botAI->GetQuestClockMs()))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_DUEL_SPOT:
        {
            // #201 (#612): DUEL_SPOT -> IDLE (AC NewRpgAction.cpp:343-350 outdoor-pvp pattern). BT-044 (owner
            // 2026-11-08): a seeded bot also leaves after the visit's 30 minutes, like a natural one; before, it stayed
            // until the spot was disabled, a BG / arena / queue, or a group with a real player, and stopped levelling.
            auto* data = std::get_if<NewRpgInfo::DuelSpot>(&info.data);
            if (!data)
                return false;
            bool leave = info.HasStatusPersisted(statusDuelSpotDuration) ||
                         data->spotIndex >= sPlayerbotAIConfig->duelSpots.size() || !sPlayerbotAIConfig->duelSpotEnable ||
                         bot->InBattleground() || bot->InArena() || bot->InBattlegroundQueue() ||
                         BotLfg()->GetState(bot->GetGUID()) != lfg::LFG_STATE_NONE;
            if (!leave)
            {
                if (Group* group = bot->GetGroup())
                {
                    for (GroupReference* ref = group->GetFirstMember(); ref != nullptr; ref = ref->next())
                    {
                        Player* member = ref->GetSource();
                        if (!member || member == bot)
                            continue;
                        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
                        if (!memberAI || memberAI->IsRealPlayer())
                        {
                            leave = true;
                            break;
                        }
                    }
                }
            }
            if (leave)
            {
                // #201 (wave 30): why a seeded bot left its spot (t8 saw seeded bots back on RPG statuses minutes later)
                if (data->seeded)
                    SF_LOG_DEBUG("playerbots",
                                 "[DUELSPOT] leave %s spot=%u bg=%d arena=%d bgq=%d lfg=%d disabled=%d badidx=%d",
                                 bot->GetName().c_str(), data->spotIndex, bot->InBattleground() ? 1 : 0,
                                 bot->InArena() ? 1 : 0, bot->InBattlegroundQueue() ? 1 : 0,
                                 BotLfg()->GetState(bot->GetGUID()) != lfg::LFG_STATE_NONE ? 1 : 0,
                                 sPlayerbotAIConfig->duelSpotEnable ? 0 : 1,
                                 data->spotIndex >= sPlayerbotAIConfig->duelSpots.size() ? 1 : 0);
                info.ChangeToIdle();
                sDuelSpotMgr->Leave(bot->GetGUID());
                return true;
            }
            break;
        }
        default:
            break;
    }
    return false;
}

bool NewRpgGoGrindAction::Execute(Event /*event*/)
{
    // #890 (BEYOND AC): no quest-giver detour while the bot's roam trip holds it for a transport leg - the detour to an NPC on
    // the Orgrimmar tower walked the waiting bot up and down the ramp and reset its dock wait (wait-again x12).
    if (!RoamTransport::HoldsForTransportLeg(bot) && SearchQuestGiverAndAcceptOrReward())
        return true;

    if (auto* data = std::get_if<NewRpgInfo::GoGrind>(&botAI->GetRpgInfo().data))
    {
        if (MoveFarTo(GrindMoveTarget(bot, data->pos, pathFinderDis)))
            return true;
        // Small nudge so the next tick's MoveFarTo starts from a
        // slightly different position. Kept small so it doesn't look
        // like the bot is abandoning its destination.
        return MoveRandomNear(10.0f);
    }

    return false;
}

bool NewRpgGoCampAction::Execute(Event /*event*/)
{
    // #890 (BEYOND AC): no quest-giver detour while the bot's roam trip holds it for a transport leg - the detour to an NPC on
    // the Orgrimmar tower walked the waiting bot up and down the ramp and reset its dock wait (wait-again x12).
    if (!botAI->GetRpgInfo().auctionTripActive && !RoamTransport::HoldsForTransportLeg(bot) && SearchQuestGiverAndAcceptOrReward())
        return true;

    if (auto* data = std::get_if<NewRpgInfo::GoCamp>(&botAI->GetRpgInfo().data))
    {
        if (botAI->GetRpgInfo().auctionTripActive)
        {
            WorldPosition const dest = data->pos;
            return MoveFarOnQuestTrip(dest);
        }
        if (MoveFarTo(data->pos))
            return true;
        return MoveRandomNear(10.0f);
    }

    return false;
}

namespace
{
// MoP 5.4.8 ships no src/server/game/Maps/AreaDefines.h, so AC's AREA_NAGRAND is not available
// by name; 3518 is the Nagrand zone id (Halaa, OutdoorPvPNA).
constexpr uint32 AREA_NAGRAND = 3518;
} // namespace

bool NewRpgOutdoorPvpAction::Execute(Event /*event*/)
{
    if (!bot->IsPvP())
    {
        botAI->GetRpgInfo().ChangeToIdle();
        return false;
    }
    if (IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL) || !bot->IsOutdoorPvPActive())
        return false;

    uint32 zoneId = bot->GetZoneId();
    OutdoorPvP* outdoorPvP = sOutdoorPvPMgr->GetOutdoorPvPToZoneId(zoneId);
    if (!outdoorPvP || zoneId == AREA_NAGRAND)
    {
        botAI->GetRpgInfo().ChangeToIdle();
        return false;
    }

    OutdoorPvP::OPvPCapturePointMap const& capturePointMap = BotGetCapturePoints(outdoorPvP);

    NewRpgInfo& info = botAI->GetRpgInfo();
    auto* dataPtr = std::get_if<NewRpgInfo::OutdoorPvP>(&info.data);
    if (!dataPtr)
        return false;
    auto& data = *dataPtr;
    // Re-resolve stored lowguid from the capture point map each tick (avoids dangling pointers).
    // MoP keys OPvPCapturePointMap by that same lowguid, so the stored id is the map key itself.
    OPvPCapturePoint* objective = nullptr;
    if (data.capturePointSpawnId && !capturePointMap.empty())
    {
        auto it = capturePointMap.find(data.capturePointSpawnId);
        if (it != capturePointMap.end())
        {
            OPvPCapturePoint* capturePoint = it->second;
            if (capturePoint && capturePoint->m_capturePoint)
            {
                float threshold = BotGetCapturePointMinValue(capturePoint);
                float slider = BotGetCapturePointSlider(capturePoint);
                TeamId faction = bot->GetTeamId();
                SF_LOG_DEBUG("playerbots", "[New RPG] Bot %s with faction %u is evaluating existing RPG objective %s with threshold %f and slider value %f", bot->GetName().c_str(), uint32(faction), capturePoint->m_capturePoint->GetName().c_str(), threshold, slider);
                if ((faction == TEAM_HORDE && slider >= -threshold) ||
                    (faction == TEAM_ALLIANCE && slider <= threshold))
                    objective = capturePoint;
            }
        }
        if (!objective)
            data.capturePointSpawnId = 0;
    }

    if (!objective)
    {
        objective = SelectNewObjective(capturePointMap);
        if (!objective)
        {
            botAI->GetRpgInfo().ChangeToIdle();
            return true;
        }
        // AC reads objective->m_capturePointSpawnId here; SkyFire carries the same lowguid on
        // m_capturePointGUID (a plain uint32), which is what the map is keyed by.
        data.capturePointSpawnId = objective->m_capturePointGUID;
        SF_LOG_DEBUG("playerbots", "[New RPG] Bot %s selected outdoor PvP target capturePointSpawnId %u", bot->GetName().c_str(), uint32(data.capturePointSpawnId));
    }

    GameObject* objectiveGO = objective->m_capturePoint;
    if (!objectiveGO)
        return false;

    if (objectiveGO->GetGoType() != GAMEOBJECT_TYPE_CAPTURE_POINT)
        return false;

    float radius = objectiveGO->GetGOInfo()->capturePoint.radius / 2.0f;
    if (!objectiveGO->IsWithinDistInMap(bot, radius))
        return MoveFarTo(WorldPosition(objectiveGO));

    return PatrolCapturePoint(objectiveGO, radius);
}

OPvPCapturePoint* NewRpgOutdoorPvpAction::SelectNewObjective(OutdoorPvP::OPvPCapturePointMap const& capturePointMap)
{
    OPvPCapturePoint* objective = nullptr;
    TeamId faction = bot->GetTeamId();
    std::vector<OPvPCapturePoint*> candidateObjectives;

    if (capturePointMap.empty())
    {
        botAI->GetRpgInfo().ChangeToIdle();
        return objective;
    }
    for (auto const& [lowguid, point] : capturePointMap)
    {
        GameObject* capturePointObject = point->m_capturePoint;
        if (!capturePointObject)
            continue;

        float threshold = BotGetCapturePointMinValue(point);
        float slider = BotGetCapturePointSlider(point);
        if (faction == TEAM_HORDE && slider > -threshold)
            candidateObjectives.push_back(point);
        else if (faction == TEAM_ALLIANCE && slider < threshold)
            candidateObjectives.push_back(point);
    }
    if (candidateObjectives.empty())
    {
        SF_LOG_DEBUG("playerbots", "[New RPG] Bot %s found no valid outdoor PvP objectives to capture", bot->GetName().c_str());
        botAI->GetRpgInfo().ChangeToIdle();
        return objective;
    }
    int randomIndex = urand(0, candidateObjectives.size() - 1);
    objective = candidateObjectives[randomIndex];
    return objective;
}

bool NewRpgOutdoorPvpAction::PatrolCapturePoint(GameObject* objectiveGO, float radius)
{
    if (IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL))
        return false;

    // Randomly pause at the current spot before picking a new patrol point
    if (urand(0, 2) == 0)
        return ForceToWait(urand(3000, 6000));

    float patrolRadius = radius * 0.8f;

    // #399: AC calls MoveRandomNear(patrolRadius, MOVEMENT_NORMAL, objectiveGO) (NewRpgOutdoorPvP.cpp:130), but its
    // MoveRandomNear never reads that centre (NewRpgBaseAction.cpp:243, unused since upstream #2217): it hops around
    // the bot and validates each 13-32 yd hop as ONE straight segment with Map::CanReachPositionAndGetValidCoords, whose
    // slope test (PathGenerator::IsWalkableClimb, Map.cpp:4629) refuses any segment that rises or falls more than about
    // the bot's collision height (~2 yd). On the hill of a Hellfire tower that refuses nearly every hop (the one hop
    // made rose 1.3 yd), so the bot waited for good (MoP, Stadium, 2026-10-03: 1 hop in 120 s).
    // Extending AC's intent (the centre it already passes): sample the hop around the capture point itself, within
    // patrolRadius, and validate the navmesh path the bot will actually walk segment by segment instead of one
    // straight line. Same guards as MoveRandomNear (path type, reachability, water, the #61 longest-short-hop
    // fallback); the destination always stays inside the capture radius.
    Map* map = bot->GetMap();
    if (!map)
        return ForceToWait(urand(3000, 6000));

    float const cx = objectiveGO->GetPositionX();
    float const cy = objectiveGO->GetPositionY();
    float const cz = objectiveGO->GetPositionZ();
    float const minHop = 0.25f * patrolRadius;
    float bestHop = 0.0f, bestX = 0.0f, bestY = 0.0f, bestZ = 0.0f;
    uint32 rejPath = 0, rejReach = 0, rejWater = 0, rejOut = 0;
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        float distance, angle;
        // Deterministic scenarios (HARNESS-SPEC-botscenario-v2 G3.4) get the same golden-angle sweep as MoveRandomNear.
        if (!BotScenario::NextRandomNearAngle(bot, patrolRadius, angle, distance))
        {
            distance = static_cast<float>(rand_norm()) * patrolRadius;  // uniform in distance, like the duel-spot patrol
            angle = static_cast<float>(rand_norm()) * 2.0f * static_cast<float>(M_PI);
        }
        float dx = cx + distance * std::cos(angle);
        float dy = cy + distance * std::sin(angle);
        float dz = cz;
        float const h = map->GetHeight(bot->GetPhaseMask(), dx, dy, cz + 10.0f);
        if (h > INVALID_HEIGHT && std::fabs(h - cz) <= 30.0f)
            dz = h + 0.2f;

        PathGenerator path(bot);
        path.CalculatePath(dx, dy, dz);
        // PORT: SkyFire's PathGenerator has no PATHFIND_FARFROMPOLY flag (LoA marks a start or end far from the mesh), so
        // such a path cannot be reported and only NORMAL and INCOMPLETE are accepted.
        uint32 const typeOk = PATHFIND_NORMAL | PATHFIND_INCOMPLETE;
        if ((path.GetPathType() & ~typeOk) || path.GetPath().empty())
        {
            ++rejPath;
            continue;
        }

        // Walk the path's own ~4 yd smooth-path segments (SMOOTH_PATH_STEP_SIZE) through the same per-segment check
        // MoveRandomNear applies to its one straight segment; a refused segment ends the hop at the last one that passed.
        // Done here rather than with the Map.cpp:4547 path overload: that one also tests the degenerate first segment
        // (bot position -> first path point, same x/y), where getSlopeAngle divides by a zero floor distance and the
        // slope test fails.
        bool fullPath = true;
        float px = bot->GetPositionX(), py = bot->GetPositionY(), pz = bot->GetPositionZ();
        for (G3D::Vector3 const& point : path.GetPath())
        {
            float sx = point.x, sy = point.y, sz = point.z;
            if ((sx - px) * (sx - px) + (sy - py) * (sy - py) < 0.25f)
                continue;
            if (!BotCanReachPositionAndGetValidCoords(map, bot, px, py, pz, sx, sy, sz))
            {
                fullPath = false;
                break;
            }
            px = sx;
            py = sy;
            pz = sz;
        }
        dx = px;
        dy = py;
        dz = pz;
        if (map->IsInWater(dx, dy, dz))
        {
            ++rejWater;
            continue;
        }
        if (objectiveGO->GetExactDist2d(dx, dy) > radius)
        {
            ++rejOut;
            continue;
        }

        float const hop = bot->GetExactDist2d(dx, dy);
        if (!fullPath || hop < minHop)
        {
            if (!fullPath)
                ++rejReach;
            if (hop >= 3.0f && hop > bestHop)
            {
                bestHop = hop;
                bestX = dx;
                bestY = dy;
                bestZ = dz;
            }
            continue;
        }

        if (MoveTo(bot->GetMapId(), dx, dy, dz, false, false, false, true, MovementPriority::MOVEMENT_NORMAL))
        {
            BotScenario::LogTarget(bot, "rnd", nullptr, dx, dy, dz, patrolRadius);
            return true;
        }
    }

    if (bestHop > 0.0f && MoveTo(bot->GetMapId(), bestX, bestY, bestZ, false, false, false, true, MovementPriority::MOVEMENT_NORMAL))
    {
        BotScenario::LogTarget(bot, "rnd", nullptr, bestX, bestY, bestZ, patrolRadius);
        return true;
    }

    if (sPlayerbotAIConfig->debugBotNames.count(bot->GetName()) || BotScenario::WantsTrail(bot))
        SF_LOG_DEBUG("playerbots", "[OPVP] %s patrol: no hop around %s (%.1f,%.1f,%.1f) r=%.1f from (%.1f,%.1f,%.1f) rej path=%u reach=%u water=%u out=%u",
                     bot->GetName().c_str(), objectiveGO->GetName().c_str(), cx, cy, cz, patrolRadius, bot->GetPositionX(),
                     bot->GetPositionY(), bot->GetPositionZ(), rejPath, rejReach, rejWater, rejOut);

    return ForceToWait(urand(3000, 6000));
}

bool NewRpgWanderRandomAction::Execute(Event /*event*/)
{
    if (SearchQuestGiverAndAcceptOrReward())
        return true;

    NewRpgInfo& info = botAI->GetRpgInfo();
    auto* data = std::get_if<NewRpgInfo::WanderRandom>(&info.data);
    if (!data)
        return false;

    // BT-253: nobody wanders the streets of a town without a reason; a bot there runs errands instead.
    if (bot->HasFlag(PLAYER_FIELD_PLAYER_FLAGS, PLAYER_FLAGS_RESTING))
    {
        info.ChangeToWanderNpc();
        return true;
    }

    // BT-252: the patrol stays around where it began instead of drifting step by step over the hills.
    if (data->anchor == WorldPosition())
    {
        data->anchor = WorldPosition(bot);
        data->startXp = bot->GetUInt32Value(PLAYER_FIELD_XP);
        data->startLevel = bot->getLevel();
    }
    return PatrolNear(data->anchor, RoamPolicy::WANDER_LEASH_YARDS);
}

namespace
{
// BT-253: errand targets within this range; a town's bank, auction house and inn are rarely further from its centre.
constexpr float ERRAND_RANGE = 200.0f;
// Stand this far in front of the NPC or mailbox, as a player does.
constexpr float ERRAND_STAND_YARDS = 2.5f;
// BT-776: a station (cooking fire, anvil, forge) counts for a crafting visit only inside a town: with a vendor, innkeeper,
// banker, auctioneer, repairer or trainer this close. A camp fire in the field, among hostile mobs, does not.
constexpr float CRAFT_TOWN_YARDS = 40.0f;

using ErrandPolicy::Errand;
using ErrandTargets = std::array<WorldObject*, size_t(Errand::Gear) + 1>;

// BT-925: an errand target the loop guard holds for this bot (it stood still short of it for the errand's time from about
// where it stands now) is no target: the errand goes elsewhere or not at all, and a due auction visit waits.
bool ErrandTargetHeld(PlayerbotAI* botAI, Player* bot, WorldObject const* object)
{
    return sPlayerbotAIConfig->walkLoopGuardEnable &&
           LoopGuardPolicy::GoalHeld(botAI->GetTripSpots(), bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(),
                                     object->GetPositionX(), object->GetPositionY(), object->GetPositionZ(), getMSTime());
}

void Keep(ErrandTargets& targets, Errand errand, WorldObject* object, Player* bot)
{
    WorldObject*& slot = targets[size_t(errand)];
    if (!slot || bot->GetExactDist(object) < bot->GetExactDist(slot))
        slot = object;
}

// The nearest friendly target of every errand, and what the bot needs, in one scan (once per errand, not per tick).
ErrandTargets FindErrandTargets(PlayerbotAI* botAI, Player* bot, ErrandPolicy::Town& town)
{
    ErrandTargets targets{};
    bool const auctionDue = BotAuction::SoakVisitDue(botAI, bot);
    // BT-925: one cheap look at the book before the scans test every candidate against it.
    bool const guardHolds = sPlayerbotAIConfig->walkLoopGuardEnable && LoopGuardPolicy::AnyHeld(botAI->GetTripSpots(), getMSTime());
    // BT-323: Dual Talent Specialization for its PvP set is bought at a class trainer, like a player.
    bool const wantsDualSpec = BotPvpTalents::WantsDualSpec(bot);
    // BT-776: a recipe the bot knows would raise a skill: the station it needs (0 for none) is a target of the errand.
    // BT-778: the primary skill of its stored pair the bot has yet to learn at a trainer (0 for none).
    uint32 const professionSkill = BotTraining::FirstRankWanted(botAI, bot);
    std::vector<uint32> craftFoci;
    bool const craftWanted = BotCrafting::SkillVisitWanted(botAI, bot, craftFoci);
    bool const craftNeedsStation = std::any_of(craftFoci.begin(), craftFoci.end(), [](uint32 f) { return f != 0; });
    std::map<uint32, WorldObject*> stations;  // nearest town station of each kind the recipes need
    std::vector<Creature*> townFolk;
    // Gear audit 2026-12-06: the vendors in reach, for the gear errand (GearErrand.h).
    bool const gearWanted = GearErrand::Wanted(bot);
    std::vector<Creature*> vendors;
    std::list<Unit*> units;
    Skyfire::AnyUnitInObjectRangeCheck unitCheck(bot, ERRAND_RANGE);
    Skyfire::UnitListSearcher<Skyfire::AnyUnitInObjectRangeCheck> unitSearcher(bot, units, unitCheck);
    bot->VisitNearbyObject(ERRAND_RANGE, unitSearcher);
    for (Unit* unit : units)
    {
        Creature* creature = unit ? unit->ToCreature() : nullptr;
        if (!creature || !creature->IsInWorld() || !creature->IsAlive() || creature->IsHostileTo(bot) ||
            creature->IsInCombat() || (guardHolds && ErrandTargetHeld(botAI, bot, creature)))
            continue;
        if (craftNeedsStation &&
            creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_REPAIR | UNIT_NPC_FLAG_VENDOR | UNIT_NPC_FLAG_BANKER |
                                                    UNIT_NPC_FLAG_AUCTIONEER | UNIT_NPC_FLAG_INNKEEPER | UNIT_NPC_FLAG_TRAINER))
            townFolk.push_back(creature);
        if (professionSkill && creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_TRAINER) &&
            BotTraining::TeachesFirstRank(bot, creature, professionSkill))
            Keep(targets, Errand::Profession, creature, bot);
        if (creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_REPAIR))
            Keep(targets, Errand::Repair, creature, bot);
        if (creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_VENDOR))
        {
            Keep(targets, Errand::Vendor, creature, bot);
            if (gearWanted)
                vendors.push_back(creature);
        }
        if (creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_BANKER))
            Keep(targets, Errand::Bank, creature, bot);
        if (creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_AUCTIONEER))
        {
            FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(creature->getFaction());
            bool const allianceHouse = faction && (faction->ourMask & FACTION_MASK_ALLIANCE);
            bool const hordeHouse = faction && !allianceHouse && (faction->ourMask & FACTION_MASK_HORDE);
            if (!auctionDue || (bot->GetTeam() == ALLIANCE ? allianceHouse : hordeHouse))
                Keep(targets, Errand::Auction, creature, bot);
        }
        if (creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_INNKEEPER))
            Keep(targets, Errand::Inn, creature, bot);
        if (creature->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_TRAINER_CLASS))
        {
            CreatureTemplate const* info = creature->GetCreatureTemplate();
            if (info && info->trainer_type == TRAINER_TYPE_CLASS && info->trainer_class == bot->getClass() &&
                (wantsDualSpec || BotTraining::CountLearnableAt(bot, creature)))
                Keep(targets, Errand::Trainer, creature, bot);
        }
    }

    std::list<GameObject*> objects;
    Skyfire::GameObjectInRangeCheck objectCheck(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), ERRAND_RANGE);
    Skyfire::GameObjectListSearcher<Skyfire::GameObjectInRangeCheck> objectSearcher(bot, objects, objectCheck);
    bot->VisitNearbyGridObject(ERRAND_RANGE, objectSearcher);
    for (GameObject* object : objects)
    {
        if (!object || !object->IsInWorld() || !object->isSpawned() || (guardHolds && ErrandTargetHeld(botAI, bot, object)))
            continue;
        if (object->GetGoType() == GAMEOBJECT_TYPE_MAILBOX)
            Keep(targets, Errand::Mailbox, object, bot);
        // The station is a real object in town (a cooking fire, an anvil, a forge) the core's spell focus check will find.
        else if (craftNeedsStation && object->GetGoType() == GAMEOBJECT_TYPE_SPELL_FOCUS &&
                 std::find(craftFoci.begin(), craftFoci.end(), object->GetGOInfo()->spellFocus.focusId) != craftFoci.end() &&
                 SkillCraftPolicy::FocusReachable(object->GetGOInfo()->spellFocus.dist))
            for (Creature* folk : townFolk)
                if (object->GetExactDist(folk) <= CRAFT_TOWN_YARDS)
                {
                    WorldObject*& slot = stations[object->GetGOInfo()->spellFocus.focusId];
                    if (!slot || bot->GetExactDist(object) < bot->GetExactDist(slot))
                        slot = object;
                    break;
                }
    }
    // The first kind of recipe (the surest skill point) with a place in this town: its station, or for a recipe that needs
    // none a corner of town where people wait (the inn, else a mailbox or the bank).
    for (uint32 focus : craftFoci)
    {
        if (focus)
        {
            auto const station = stations.find(focus);
            if (station != stations.end())
            {
                targets[size_t(Errand::Craft)] = station->second;
                break;
            }
            continue;
        }
        for (Errand corner : { Errand::Inn, Errand::Mailbox, Errand::Bank })
            if (targets[size_t(corner)])
            {
                targets[size_t(Errand::Craft)] = targets[size_t(corner)];
                break;
            }
        if (targets[size_t(Errand::Craft)])
            break;
    }

    if (gearWanted)
        if (Creature* gearVendor = GearErrand::FindVendor(botAI, bot, vendors))
            targets[size_t(Errand::Gear)] = gearVendor;

    town.needsRepair = BotRepair::NeedsRepair(bot);
    town.needsVendor = BotSale::TripWanted(botAI, bot);
    town.needsTraining = targets[size_t(Errand::Trainer)] != nullptr;
    town.hasMail = bot->unReadMails > 0;
    town.repairer = targets[size_t(Errand::Repair)] != nullptr;
    town.vendor = targets[size_t(Errand::Vendor)] != nullptr;
    town.trainer = town.needsTraining;
    town.mailbox = targets[size_t(Errand::Mailbox)] != nullptr;
    town.banker = targets[size_t(Errand::Bank)] != nullptr;
    town.auctioneer = targets[size_t(Errand::Auction)] != nullptr;
    town.innkeeper = targets[size_t(Errand::Inn)] != nullptr;
    town.needsProfession = professionSkill != 0;
    town.professionTrainer = targets[size_t(Errand::Profession)] != nullptr;
    town.gearVendor = targets[size_t(Errand::Gear)] != nullptr;
    town.needsGear = town.gearVendor;
    town.needsCraft = craftWanted;
    town.craftSpot = targets[size_t(Errand::Craft)] != nullptr;
    town.auctionDue = town.auctioneer && auctionDue;
    return targets;
}

bool SoakAuctionVisitReady(PlayerbotAI* botAI, Player* bot)
{
    // The cheap gate first: the town scan runs only for a bot whose visit is due.
    if (!BotAuction::SoakVisitDue(botAI, bot))
        return false;

    ErrandPolicy::Town town;
    FindErrandTargets(botAI, bot, town);
    return town.auctionDue;
}

// A gesture of a player waiting at a counter.
uint32 IdleGesture()
{
    static uint32 const gestures[] = {EMOTE_ONESHOT_TALK, EMOTE_ONESHOT_QUESTION, EMOTE_ONESHOT_LAUGH,
                                      EMOTE_ONESHOT_POINT, EMOTE_ONESHOT_YES, EMOTE_ONESHOT_NO};
    return gestures[urand(0, std::size(gestures) - 1)];
}
}  // namespace

bool NewRpgWanderNpcAction::Execute(Event /*event*/)
{
    NewRpgInfo& info = botAI->GetRpgInfo();
    auto* dataPtr = std::get_if<NewRpgInfo::WanderNpc>(&info.data);
    if (!dataPtr)
        return false;

    auto& data = *dataPtr;
    bool const auctionErrand = data.npcOrGo && Errand(data.errand) == Errand::Auction;
    if (!auctionErrand && (data.npcOrGo || !SoakAuctionVisitReady(botAI, bot)) && SearchQuestGiverAndAcceptOrReward())
        return true;

    // BT-778: a walk to a profession trainer outside the town goes on until the bot is near it; then the town errand below finds
    // the trainer in reach. The walk ends with its time, a map change or the wandering status.
    if (data.farActive && !data.npcOrGo)
    {
        bool const sameMap = bot->GetMapId() == data.farDest.GetMapId();
        if (!ProfessionTrainerPolicy::FarTripMayContinue(data.farSinceMs, getMSTime(), sameMap))
        {
            data.farActive = false;
            info.ChangeToIdle();
            return true;
        }
        if (bot->GetExactDist(&data.farDest) > ProfessionTrainerPolicy::FAR_ARRIVE_YARDS)
            return MoveFarTo(data.farDest);

        data.farActive = false;
        BotTraining::ClearFirstRankTry(bot);
    }

    if (!data.npcOrGo)
    {
        // A quest giver with something to offer first, then an errand (BT-253), then AC's random NPC visit.
        BotGuid npcOrGo = BotGuid::Empty;
        Errand errand = Errand::None;
        uint32 const nowMs = getMSTime();
        bool const forcePaused = info.lastForcedAuctionMs && getMSTimeDiff(info.lastForcedAuctionMs, nowMs) < 10 * MINUTE * IN_MILLISECONDS;
        if (!forcePaused && BotAuction::SoakVisitDue(botAI, bot))
        {
            ErrandPolicy::Town town;
            ErrandTargets const targets = FindErrandTargets(botAI, bot, town);
            // A higher need (repair, vendor, trainer, mail) still comes first; otherwise the due auction visit.
            Errand const chosen = town.auctionDue ? ErrandPolicy::Choose(town, 0) : Errand::None;
            // The live soak counted trips that arrived but no auctioneer arrival: say what a due bot picks and why.
            WorldObject const* auctioneer = targets[size_t(Errand::Auction)];
            SF_LOG_INFO("playerbots", "[AUCTION] errand %s: picks %s (repair=%u vendor=%u training=%u mail=%u auctioneer=%s)",
                        bot->GetName().c_str(), ErrandPolicy::Name(chosen), unsigned(town.needsRepair && town.repairer),
                        unsigned(town.needsVendor && town.vendor), unsigned(town.needsTraining && town.trainer),
                        unsigned(town.hasMail && town.mailbox),
                        auctioneer ? (std::to_string(uint32(bot->GetExactDist(auctioneer))) + " yd").c_str() : "none");
            if (chosen != Errand::None && targets[size_t(chosen)])
            {
                errand = chosen;
                npcOrGo = targets[size_t(chosen)]->GetGUID();
                if (chosen == Errand::Auction)
                    info.lastForcedAuctionMs = nowMs ? nowMs : 1;
            }
        }
        // BT-778: a profession of its stored pair to learn comes before idling: the trainer in reach, else a walk to the nearest
        // one on this map.
        if (npcOrGo.IsEmpty())
            if (uint32 const wanted = BotTraining::FirstRankWanted(botAI, bot))
            {
                ErrandPolicy::Town town;
                ErrandTargets const targets = FindErrandTargets(botAI, bot, town);
                if (town.professionTrainer && ErrandPolicy::Choose(town, 0) == Errand::Profession)
                {
                    errand = Errand::Profession;
                    npcOrGo = targets[size_t(Errand::Profession)]->GetGUID();
                    BotTraining::NoteFirstRankTry(bot);
                    SF_LOG_INFO("playerbots", "[PROFESSION] %s level=%u goes to %s to learn skill=%u (%.0f yd)",
                                bot->GetName().c_str(), uint32(bot->getLevel()),
                                targets[size_t(Errand::Profession)]->GetName().c_str(), wanted,
                                bot->GetExactDist(targets[size_t(Errand::Profession)]));
                }
                else if (!town.professionTrainer)
                {
                    uint32 trainerMap = 0, trainerEntry = 0;
                    float x = 0, y = 0, z = 0;
                    bool const found = !data.farTried && BotTraining::FindFarTrainer(bot, wanted, trainerMap, x, y, z, trainerEntry);
                    // No trainer on this map: the answer holds until the bot moves, so the next try waits longer.
                    BotTraining::NoteFirstRankTry(bot, !data.farTried && !found);
                    if (found)
                    {
                        data.farActive = true;
                        data.farTried = true;
                        data.farSinceMs = getMSTime();
                        data.farDest = WorldPosition(trainerMap, x, y, z);
                        SF_LOG_INFO("playerbots", "[PROFESSION] %s level=%u walks to trainer %u to learn skill=%u (%.0f yd)",
                                    bot->GetName().c_str(), uint32(bot->getLevel()), trainerEntry, wanted,
                                    bot->GetExactDist(&data.farDest));
                        return true;
                    }
                    if (!data.farTried)
                        SF_LOG_INFO("playerbots", "[PROFESSION] %s level=%u has no trainer for skill=%u on map %u within reach",
                                    bot->GetName().c_str(), uint32(bot->getLevel()), wanted, bot->GetMapId());
                }
            }
        // BT-811: a recipe the bot could craft but no station or corner in reach: walk to the nearest town (an innkeeper) on this map
        // once in a while; the crafting errand is chosen there.
        if (npcOrGo.IsEmpty() && !data.farTried && BotCrafting::HubTripDue(botAI, bot))
        {
            ErrandPolicy::Town town;
            FindErrandTargets(botAI, bot, town);
            if (town.needsCraft && !town.craftSpot)
            {
                BotCrafting::NoteHubTrip(bot);
                uint32 hubMap = 0, hubEntry = 0;
                float x = 0, y = 0, z = 0;
                if (BotCrafting::FindFarHub(bot, hubMap, x, y, z, hubEntry))
                {
                    data.farActive = true;
                    data.farTried = true;
                    data.farSinceMs = getMSTime();
                    data.farDest = WorldPosition(hubMap, x, y, z);
                    SF_LOG_INFO("playerbots", "[CRAFT] %s level=%u walks to town %u to craft (%.0f yd)", bot->GetName().c_str(),
                                uint32(bot->getLevel()), hubEntry, bot->GetExactDist(&data.farDest));
                    return true;
                }
            }
        }
        if (npcOrGo.IsEmpty())
            npcOrGo = ChooseNpcOrGameObjectToInteract(true);
        if (npcOrGo.IsEmpty() && !BotScenario::PickNearest(bot))
        {
            ErrandPolicy::Town town;
            ErrandTargets const targets = FindErrandTargets(botAI, bot, town);
            errand = ErrandPolicy::Choose(town, urand(0, 99));
            if (errand != Errand::None)
                npcOrGo = targets[size_t(errand)]->GetGUID();
            if (errand == Errand::Profession)
                BotTraining::NoteFirstRankTry(bot);
        }
        if (npcOrGo.IsEmpty())
            npcOrGo = ChooseNpcOrGameObjectToInteract();
        if (npcOrGo.IsEmpty())
        {
            // No npc can be found, switch to IDLE
            BotScenario::LogTarget(bot, "none", nullptr, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
            info.ChangeToIdle();
            return true;
        }

        data.npcOrGo = npcOrGo;
        data.lastReach = 0;
        data.errand = uint8(errand);
        if (errand == Errand::Craft)
            BotCrafting::OnVisitChosen(bot);
        if (errand == Errand::Gear)
            GearErrand::OnStart(bot, ObjectAccessor::GetCreature(*bot, npcOrGo));
        data.dwellMs = errand != Errand::None ? ErrandPolicy::DwellMs(errand, urand(0, 99)) : npcStayTime;
        WorldObject* s = ObjectAccessor::GetWorldObject(*bot, npcOrGo);
        LoopGuardPolicy::StartErrandStretch(data.stretch, s ? bot->GetExactDist(s) : -1.0f, botAI->GetQuestClockMs());
        if (s)
        {
            BotScenario::LogTarget(bot, "npc", s, s->GetPositionX(), s->GetPositionY(), s->GetPositionZ());
            if (sPlayerbotAIConfig->debugBotNames.count(bot->GetName()))
                SF_LOG_DEBUG("playerbots", "[ERRAND] %s goes to %s (%s, %.0f yd), stays %u s", bot->GetName().c_str(),
                             s->GetName().c_str(), ErrandPolicy::Name(errand), bot->GetExactDist(s),
                             data.dwellMs / IN_MILLISECONDS);
        }
        return true;
    }

    bool const debugBot = !sPlayerbotAIConfig->debugBotNames.empty() && sPlayerbotAIConfig->debugBotNames.count(bot->GetName());

    WorldObject* object = ObjectAccessor::GetWorldObject(*bot, data.npcOrGo);
    if (!object || !object->IsInWorld() || object->GetMapId() != bot->GetMapId())
    {
        // The target despawned or left: pick the next one.
        data.npcOrGo = BotGuid::Empty;
        data.lastReach = 0;
        return false;
    }
    Errand const errand = Errand(data.errand);
    // A station works when the bot stands inside half its range (the core's spell focus search), so a crafting visit
    // arrives at the spot in front of it, not at the 5.5 yards of an NPC conversation.
    bool const within = errand == Errand::Craft ? bot->GetExactDist(object) <= ERRAND_STAND_YARDS + 1.0f
                                                : IsWithinInteractionDist(object);
    if (debugBot)
        SF_LOG_DEBUG("playerbots", "[RPGNPC] %s npc=%s object=%d withinDist=%d waitingMove=%d dist=%.1f",
                     bot->GetName().c_str(), data.npcOrGo.ToString().c_str(), object ? 1 : 0, within ? 1 : 0,
                     IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL) ? 1 : 0,
                     object ? bot->GetExactDist(object) : -1.0f);

    // BT-925 review (build 82): the last stretch of the walk, for the loop guard when the errand runs out.
    if (!within && !data.lastReach)
        LoopGuardPolicy::NoteErrandDistance(data.stretch, bot->GetExactDist(object), botAI->GetQuestClockMs());

    if (within)
    {
        if (!data.lastReach)
        {
            // Arrived: stop at the counter, face it, and stay (seated at the inn) like a player doing business.
            data.lastReach = getMSTime();
            data.nextGestureMs = ErrandPolicy::NextGestureMs(urand(0, 99));
            if (bot->isMoving())
                bot->StopMoving();
            bot->SetFacingToObject(object);
            if (ErrandPolicy::SitsThere(errand))
                bot->SetStandState(UNIT_STAND_STATE_SIT);
            if (bot->CanInteractWithQuestGiver(object))
                InteractWithNpcOrGameObjectForQuest(data.npcOrGo);
            if (errand == Errand::Bank)
                BankErrand::OnArrival(botAI, bot, object);
            // BT-778: the first rank is bought by the training trigger once the bot stands at the trainer.
            if (errand == Errand::Profession)
                BotTraining::Forget(bot);
            if (errand == Errand::Trainer)
                BotPvpTalents::BuyDualSpec(bot, object->ToCreature());  // BT-323
            // Gear audit 2026-12-06: the vendor of the gear errand sells what the bot came for.
            if (errand == Errand::Gear)
                GearErrand::OnArrival(botAI, bot, object->ToCreature());
            // Design decision 0033: at the auctioneer or a mailbox a random bot does business; the work runs on the world thread.
            if (errand == Errand::Auction || errand == Errand::Mailbox)
                BotAuction::OnErrandArrival(botAI, bot, object, errand == Errand::Auction);
            // BT-776: at its station a bot makes what raises a skill (CraftableSkillTrigger) for as long as it works.
            if (errand == Errand::Craft)
                BotCrafting::OnVisitStart(bot);
            return true;
        }

        uint32 const stayed = GetMSTimeDiffToNow(data.lastReach);
        // A visit that is still working keeps the bot at the counter; it ends by itself within AuctionVisitPolicy::VISIT_TIMEOUT_MS.
        // The bound is a guard only: a visit that never ends (the world thread stalled) must not hold a bot for good.
        bool const doingBusiness = (errand == Errand::Auction || errand == Errand::Mailbox) &&
                                   stayed < data.dwellMs + AuctionVisitPolicy::VISIT_TIMEOUT_MS + 15000 && BotAuction::VisitWorking(bot);
        bool const crafting = errand == Errand::Craft && stayed < data.dwellMs + SkillCraftPolicy::VISIT_MAX_MS &&
                              BotCrafting::VisitWorking(bot);
        if (stayed < data.dwellMs || doingBusiness || crafting)
        {
            if (errand != Errand::None && !crafting && stayed >= data.nextGestureMs && bot->IsStandState())
            {
                bot->HandleEmoteCommand(IdleGesture());
                data.nextGestureMs = stayed + ErrandPolicy::NextGestureMs(urand(0, 99));
            }
            return false;
        }

        // Done here: one more errand, or leave town (the next status is drawn as usual).
        BotAuction::OnErrandEnd(bot);
        if (errand == Errand::Craft)
            BotCrafting::OnVisitEnd(bot);
        // Ticket 210: a bot eating or drinking in town finishes first; its next walk waits for it (FoodRecovery.h).
        if (!bot->IsStandState() && !FoodRecovery::Recovering(botAI, bot))
            bot->SetStandState(UNIT_STAND_STATE_STAND);
        data.npcOrGo = BotGuid::Empty;
        data.lastReach = 0;
        if (errand != Errand::None)
        {
            ++data.errandsDone;
            if (!ErrandPolicy::AnotherErrand(data.errandsDone, urand(0, 99)))
            {
                info.ChangeToIdle();
                return true;
            }
        }
    }
    else
    {
        // Walk straight to a spot in front of the target, the whole way (MoveFarTo follows the real route).
        float const angle = object->GetAngle(bot);
        WorldPosition const stand(object->GetMapId(), object->GetPositionX() + std::cos(angle) * ERRAND_STAND_YARDS,
                                  object->GetPositionY() + std::sin(angle) * ERRAND_STAND_YARDS, object->GetPositionZ());
        if (errand != Errand::None ? MoveFarTo(stand) : MoveWorldObjectTo(data.npcOrGo))
        {
            if (debugBot)
                SF_LOG_DEBUG("playerbots", "[RPGNPC] %s walks to the target", bot->GetName().c_str());
            return true;
        }
        if (IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL) || bot->isMoving())
            return false;

        // NPC pathing failed (random offset in a wall, mmap hiccup, etc).
        // Take a small random step so the next tick retries from a
        // different spot instead of staring at the NPC from afar.
        bool const moved = MoveRandomNear(15.0f);
        if (debugBot)
            SF_LOG_DEBUG("playerbots", "[RPGNPC] %s MoveWorldObjectTo FAILED, MoveRandomNear=%d", bot->GetName().c_str(), moved ? 1 : 0);
        return moved;
    }

    return true;
}

bool NewRpgDoQuestAction::Execute(Event /*event*/)
{
    if (auto* step = std::get_if<NewRpgInfo::DoQuest>(&botAI->GetRpgInfo().data))
    {
        ++step->steps;  // BT-963
        step->stop = "quest giver detour";
    }
    // #890 pattern: no quest-giver detour while a roam trip holds the bot for a transport leg (a hand-in trip's route).
    if (!RoamTransport::HoldsForTransportLeg(bot) && SearchQuestGiverAndAcceptOrReward())
        return true;

    NewRpgInfo& info = botAI->GetRpgInfo();
    auto* dataPtr = std::get_if<NewRpgInfo::DoQuest>(&info.data);
    if (!dataPtr)
        return false;
    dataPtr->stop = "the step, past the detour";  // BT-963: the stops below name themselves

    // BT-211: an item fetch ends with its quest's objectives (or when another quest is picked), so the grind pick stops
    // preferring its mobs.
    QuestItemSourcePolicy::Fetch& fetch = botAI->GetItemFetch();
    if (fetch.active && (fetch.questId != dataPtr->questId ||
                         bot->GetQuestStatus(fetch.questId) != QUEST_STATUS_INCOMPLETE))
        fetch = QuestItemSourcePolicy::Fetch();
    // BT-212: the same for an interaction trip.
    QuestInteractPolicy::Trip& interactTrip = botAI->GetInteractTrip();
    if (interactTrip.active && (interactTrip.questId != dataPtr->questId ||
                                bot->GetQuestStatus(interactTrip.questId) != QUEST_STATUS_INCOMPLETE))
        interactTrip = QuestInteractPolicy::Trip();

    switch (bot->GetQuestStatus(dataPtr->questId))
    {
        case QUEST_STATUS_INCOMPLETE:
            return DoIncompleteQuest(*dataPtr);
        case QUEST_STATUS_COMPLETE:
            if (BugSquad::Enabled()) BugSquadChecks::OnQuestFinished(bot, dataPtr->questId);
            return DoCompletedQuest(*dataPtr);
        default:
            break;
    }

    info.ChangeToIdle();
    return true;
}

bool NewRpgDoQuestAction::DoIncompleteQuest(NewRpgInfo::DoQuest& data)
{
    uint32 const questId = data.questId;
    Quest const* quest = data.quest ? data.quest : sObjectMgr->GetQuestTemplate(questId);
    if (!quest)
    {
        botAI->GetRpgInfo().ChangeToIdle();
        return true;
    }

    // On MoP, objective progress is per QuestObjective rather than the 3.3.5
    // CreatureOrGOCount/ItemCount arrays; match the POI's objective index against
    // QuestObjective::StorageIndex.
    auto objectiveComplete = [this, quest](int32 storageIndex) -> bool
    {
        for (QuestObjective const& objective : BotQuestObjectives(quest))
            if (LegacyPoiIndex(objective) == storageIndex)
                return BotIsQuestObjectiveComplete(bot, quest, objective);

        return true;
    };

    auto progress = [this, quest]()
    {
        std::vector<uint32> counters;
        for (QuestObjective const& objective : BotQuestObjectives(quest))
            counters.push_back(bot->GetQuestObjectiveCounter(objective.Id));
        return counters;
    };

    if (data.pos != WorldPosition())
    {
        // the current objective is completed, clear it and pick a new one below
        if (objectiveComplete(data.objectiveIdx))
        {
            if (data.lastReachPOI && QuestRetryPolicy::Advanced(data.objectiveProgress, progress()))
                QuestRetryPolicy::OnQuestEvent(botAI->GetQuestRetries(), questId, QuestRetryPolicy::QuestEvent::Progress);
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
        }
    }

    // BT-372: an open exploration objective goes into its area trigger, where a client would report it.
    // BT-963: each label is set before its helper, since a failed trip turns the state idle and frees `data`.
    data.stop = "exploration";
    bool exploreHandled = false;
    bool const explored = DoQuestExploration(quest, data, exploreHandled);
    if (exploreHandled)
        return explored;

    // BT-211: an open item objective with a usable source (a mob, a chest, a vendor, a recipe) goes there instead of
    // the quest POI. A fetch starts only where a new POI would be picked, so the POI walk keeps the quests whose items
    // have no source.
    data.stop = "item fetch";  // BT-963
    bool fetchHandled = false;
    bool const fetched = DoQuestItemFetch(quest, data.pos == WorldPosition(), fetchHandled);
    if (fetchHandled)
        return fetched;

    // BT-212: an open creature objective whose credit comes from talking, clicking, a quest item or an object (and not
    // from a kill) goes to that creature or object; the core gives the credit for the act.
    data.stop = "interaction";  // BT-963
    bool interactHandled = false;
    bool const interacted = DoQuestInteraction(quest, data.pos == WorldPosition(), interactHandled);
    if (interactHandled)
        return interacted;

    if (data.pos == WorldPosition())
    {
        std::vector<POIInfo> poiInfo;
        if (!GetQuestPOIPosAndObjectiveIdx(questId, poiInfo))
        {
            // can't find a poi pos to go, stop doing quest for now
            botAI->GetRpgInfo().ChangeToIdle();
            return true;
        }

        uint32 rndIdx = urand(0, poiInfo.size() - 1);
        float dx = poiInfo[rndIdx].pos.x;
        float dy = poiInfo[rndIdx].pos.y;

        // z = MAX_HEIGHT as we do not know the accurate z
        // BT-926: no POI under the world where the terrain read finds nothing (QuestPoiHeight.h).
        float dz = 0.f;
        if (!QuestPoiHeight::Surface(bot->GetMap()->GetHeight(bot->GetPhaseMask(), dx, dy, MAX_HEIGHT),
                                     bot->GetMap()->GetWaterLevel(dx, dy), dz))
        {
            data.stop = "objective POI without a surface height";  // BT-963
            return false;
        }

        data.lastReachPOI = 0;
        data.pos = WorldPosition(bot->GetMapId(), dx, dy, dz);
        data.objectiveIdx = poiInfo[rndIdx].objectiveIdx;
    }

    if (bot->GetDistance(data.pos) > 10.0f && !data.lastReachPOI)
    {
        if (MoveFarTo(data.pos))
            return true;

        // Long-range sampler couldn't land a candidate - nudge the bot a short distance so the
        // next tick retries from a different position instead of sitting idle.
        return MoveRandomNear(10.0f);
    }

    // Now we are near the quest objective. Killing mobs and looting quest items is done by the
    // grind strategy.
    if (!data.lastReachPOI)
    {
        // BT-230: the stay at the POI is measured in active time, as the quest trips are.
        data.lastReachPOI = botAI->GetQuestClockMs();
        data.objectiveProgress = progress();
        // BT-152: source items with self-use spells can be needed at the objective location.
        // The existing item path validates usability and invokes the core item script and spell.
        if (IsEventQuest(quest) && quest->GetSrcItemId())
            if (Item* item = bot->GetItemByEntry(quest->GetSrcItemId()))
            {
                UseItemAction useItem(botAI, "event quest source item");
                useItem.UseQuestSourceItem(item);
            }
        return true;
    }

    if (botAI->GetQuestClockMs() - data.lastReachPOI >= poiStayTime)
    {
        if (!QuestRetryPolicy::Advanced(data.objectiveProgress, progress()))
        {
            auto& failure = botAI->GetQuestRetries()[questId];
            bool const abandon = QuestRetryPolicy::RecordFailure(failure, getMSTime(), bot->GetZoneId(), bot->getLevel(), false);
            uint32 const tries = failure.tries;
            if (abandon && bot->GetQuestStatus(questId) == QUEST_STATUS_INCOMPLETE &&
                (!BugSquad::Enabled() || BugSquadChecks::BeforeAbandon(bot, botAI, questId, "no progress at POI", &data.pos)) && DropQuest(questId))
            {
                botAI->GetRpgStatistic().questAbandoned++;
                SF_LOG_INFO("playerbots", "[QUEST] %s abandons %u %s after %u failed tries",
                    bot->GetName().c_str(), questId, quest->GetTitle().c_str(), tries);
            }
            botAI->GetRpgInfo().ChangeToIdle();
            return true;
        }
        QuestRetryPolicy::OnQuestEvent(botAI->GetQuestRetries(), questId, QuestRetryPolicy::QuestEvent::Progress);

        // clear and select another poi later
        data.lastReachPOI = 0;
        data.pos = WorldPosition();
        data.objectiveIdx = 0;
        data.stop = "progress at the POI, next POI not picked yet";  // BT-963
        return true;
    }

    // At the POI: search the area around it like a player looking for the quest's mobs and objects, in steps of 12 yd
    // or more within 30 yd of the POI (BT-252). The 8 yd random shuffles read as pacing on the spot.
    return PatrolNear(data.pos, RoamPolicy::POI_LEASH_YARDS);
}

bool NewRpgDoQuestAction::DoCompletedQuest(NewRpgInfo::DoQuest& data)
{
    uint32 const questId = data.questId;

    QuestHandInPolicy::Trip const& trip = botAI->GetHandInTrip();
    if (trip.active && trip.questId == questId)
        return DoHandInTrip();

    if (data.objectiveIdx != -1)
    {
        // quest is complete: head back to the POI with objective index -1 to hand it in
        // #322 (AC NewRpgAction.cpp:608)
        if (Quest const* quest = data.quest ? data.quest : sObjectMgr->GetQuestTemplate(questId))
            BroadcastHelper::BroadcastQuestUpdateComplete(botAI, bot, quest);
        botAI->GetRpgStatistic().questCompleted++;

        std::vector<POIInfo> poiInfo;
        if (!GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
        {
            // can't find a poi pos to reward, stop doing quest for now
            botAI->GetRpgInfo().ChangeToIdle();
            return false;
        }

        float dx = poiInfo[0].pos.x;
        float dy = poiInfo[0].pos.y;
        // BT-926: no POI under the world where the terrain read finds nothing (QuestPoiHeight.h).
        float dz = 0.f;
        if (!QuestPoiHeight::Surface(bot->GetMap()->GetHeight(bot->GetPhaseMask(), dx, dy, MAX_HEIGHT),
                                     bot->GetMap()->GetWaterLevel(dx, dy), dz))
        {
            data.stop = "hand-in POI without a surface height";  // BT-963
            return false;
        }

        data.lastReachPOI = 0;
        data.pos = WorldPosition(bot->GetMapId(), dx, dy, dz);
        data.objectiveIdx = -1;
    }

    if (data.pos == WorldPosition())
    {
        data.stop = "complete without a hand-in position";  // BT-963
        return false;
    }

    if (bot->GetDistance(data.pos) > 10.0f && !data.lastReachPOI)
    {
        if (MoveFarTo(data.pos))
            return true;

        return MoveRandomNear(10.0f);
    }

    // Near the hand-in POI; the quest itself is turned in by SearchQuestGiverAndAcceptOrReward.
    if (!data.lastReachPOI)
    {
        data.lastReachPOI = botAI->GetQuestClockMs();
        return true;
    }

    if (botAI->GetQuestClockMs() - data.lastReachPOI >= poiStayTime)
    {
        // A complete quest is retried later; BT-931: after three visits that found no ender in sight it is abandoned.
        QuestRetryPolicy::RecordFailure(botAI->GetQuestRetries()[questId], getMSTime(), bot->GetZoneId(), bot->getLevel(), true);
        NoteHandInPointVisit(questId, data.pos);
        botAI->GetRpgInfo().ChangeToIdle();
        return true;
    }

    return false;
}

// BT-959: at the "not found" timeout, one line with the first probed gate that failed, read from the nearest creature of
// an ender entry the core's grid search around the bot returns (HAND_IN_PROBE_YARDS, loaded grids, the bot's phase).
// The arrival clock restarts after a departure of LEFT_DIST, inside the trip's own budget, which still ends the trip.
void NewRpgDoQuestAction::LogHandInTimeout(QuestHandInPolicy::Trip const& trip)
{
    Quest const* quest = sObjectMgr->GetQuestTemplate(trip.questId);
    if (!quest)
        return;
    Creature* ender = nullptr;
    float enderDist = 0.0f;
    for (auto bounds = sObjectMgr->GetCreatureQuestInvolvedRelationReverseBounds(trip.questId);
         bounds.first != bounds.second; ++bounds.first)
    {
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, bounds.first->second, HAND_IN_PROBE_YARDS);
        for (Creature* creature : found)
        {
            float const dist = bot->GetExactDist(creature);
            if (!ender || dist < enderDist)
            {
                ender = creature;
                enderDist = dist;
            }
        }
    }
    QuestHandInPolicy::EnderCheck check;
    auto const objects = sObjectMgr->GetGOQuestInvolvedRelationReverseBounds(trip.questId);
    check.objectEnder = objects.first != objects.second;
    check.complete = bot->GetQuestStatus(trip.questId) == QUEST_STATUS_COMPLETE;
    check.canReward = check.complete && bot->CanRewardQuest(quest, false);
    if (ender)
    {
        check.loaded = true;
        check.alive = ender->IsAlive();
        check.samePhase = bot->InSamePhase(ender);
        check.visible = bot->CanSeeOrDetect(ender);
        check.friendly = ender->GetReactionTo(bot) > REP_UNFRIENDLY;
        check.questGiver = ender->HasFlag(UNIT_FIELD_NPC_FLAGS, UNIT_NPC_FLAG_QUESTGIVER);
        check.interact = bot->GetNPCIfCanInteractWith(ender->GetGUID(), UNIT_NPC_FLAG_QUESTGIVER) != nullptr;
    }
    SF_LOG_INFO("playerbots",
                "[QUEST] %s hand-in check at the ender of %u: %s, ender %u at %.1f yd, alive %d phase %d visible %d "
                "friendly %d questgiver %d interact %d complete %d reward %d",
                bot->GetName().c_str(), trip.questId, QuestHandInPolicy::FirstFailure(check),
                ender ? ender->GetEntry() : 0u, enderDist, check.alive, check.samePhase, check.visible, check.friendly,
                check.questGiver, check.interact, check.complete, check.canReward);
}

bool NewRpgDoQuestAction::DoHandInTrip()
{
    QuestHandInPolicy::Trip& trip = botAI->GetHandInTrip();
    // BT-830: the shared book closed this ender's spawn after the trip began.
    if (EndHandInTripIfRoadClosed())
        return true;
    WorldPosition const dest(trip.ender.map, trip.ender.x, trip.ender.y, trip.ender.z);
    if (bot->GetMapId() != trip.ender.map)
    {
        // A ride or a taxi on the route is still under way.
        if (bot->IsInFlight() || bot->GetTransport() || bot->IsBeingTeleported())
            return false;
        if (!trip.crossMap)
        {
            FailHandInTrip("left the ender's map");
            return true;
        }
        // BT-375: on the way to the ender's continent; MoveFarTo drives the boat, zeppelin or portal route and goes
        // idle when the travel graph has none.
        QuestHandInPolicy::Resume(trip, botAI->GetQuestClockMs());
        if (QuestHandInPolicy::Expired(trip, botAI->GetQuestClockMs()))
        {
            FailHandInTrip(QuestHandInPolicy::StepName(QuestHandInPolicy::Step::Expired));
            return true;
        }
        bool const moved = MoveFarTo(dest);
        if (trip.active && botAI->GetRpgInfo().GetStatus() == RPG_IDLE)
            FailHandInTrip(QuestRetryPolicy::NO_ROUTE_TO_CONTINENT);
        return moved;
    }

    QuestHandInPolicy::Resume(trip, botAI->GetQuestClockMs());
    QuestHandInPolicy::Step const step = QuestHandInPolicy::Judge(trip, botAI->GetQuestClockMs(), bot->GetExactDist(&dest));
    switch (step)
    {
        case QuestHandInPolicy::Step::NotThere:
            LogHandInTimeout(trip);
            [[fallthrough]];
        case QuestHandInPolicy::Step::Expired:
            FailHandInTrip(QuestHandInPolicy::StepName(step));
            return true;
        case QuestHandInPolicy::Step::Wait:
            // At the spawn point: SearchQuestGiverAndAcceptOrReward (Execute) walks to the ender and hands in by talking.
            return false;
        case QuestHandInPolicy::Step::Travel:
            break;
    }

    if (sPlayerbotAIConfig->questHandInFlightEnable && !trip.flightChecked && !trip.crossMap)
    {
        trip.flightChecked = true;
        if (!botAI->GetHandInFlightFailures().count(trip.questId))
        {
            TravelMgr::FlightMasterInfo const* master = nullptr;
            auto decision = SelectHandInFlight(bot, trip, master);
            if (decision.action == QuestHandInFlightPolicy::Action::GiveUp)
            {
                FailHandInTrip("no walk path and no flight");
                return true;
            }
            if (decision.reason == QuestHandInFlightPolicy::Reason::Unaffordable)
            {
                botAI->GetHandInFlightFailures().insert(trip.questId);
                SF_LOG_INFO("playerbots", "[QUEST] %s flight fell back: fare unavailable, quest %u", bot->GetName().c_str(), trip.questId);
            }
            if (decision.action == QuestHandInFlightPolicy::Action::Fly && master)
            {
                trip.flightActive = true;
                SF_LOG_INFO("playerbots", "[QUEST] %s hand-in by flight started, quest %u, node %u to %u, fare %llu",
                            bot->GetName().c_str(), trip.questId, decision.path.front(), decision.path.back(),
                            (unsigned long long)decision.fare);
                botAI->GetRpgInfo().ChangeToTravelFlight(master->templateEntry, master->pos, std::move(decision.path));
                return true;
            }
        }
    }
    return MoveFarOnQuestTrip(dest);
}

bool NewRpgTravelFlightAction::Execute(Event /*event*/)
{
    NewRpgInfo& info = botAI->GetRpgInfo();
    auto* dataPtr = std::get_if<NewRpgInfo::TravelFlight>(&info.data);
    if (!dataPtr)
        return false;

    auto& data = *dataPtr;
    QuestHandInPolicy::Trip& handIn = botAI->GetHandInTrip();
    if (handIn.active && handIn.flightActive)
    {
        QuestHandInPolicy::Resume(handIn, botAI->GetQuestClockMs());
        if (!bot->IsInFlight() && QuestHandInPolicy::Expired(handIn, botAI->GetQuestClockMs()))
        {
            HandInFlightFallback("out of time approaching master");
            return true;
        }
    }

    if (bot->IsInFlight())
    {
        data.inFlight = true;
        ContinueCrossMapTaxi();
        return false;
    }

    if (bot->GetDistance(data.flightMasterPos.GetPositionX(), data.flightMasterPos.GetPositionY(),
                         data.flightMasterPos.GetPositionZ()) > INTERACTION_DISTANCE)
        return MoveFarTo(data.flightMasterPos);

    Creature* flightMaster = bot->FindNearestCreature(data.flightMasterEntry, INTERACTION_DISTANCE * 3);
    if (!flightMaster || !flightMaster->IsAlive())
    {
        SF_LOG_DEBUG("playerbots",
                     "[New RPG] %s reached the flight master spot but found no live creature %u within %.1f yd "
                     "(bot at %.1f,%.1f,%.1f map %u) - giving up",
                     bot->GetName().c_str(), data.flightMasterEntry, INTERACTION_DISTANCE * 3, bot->GetPositionX(),
                     bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId());
        if (botAI->GetHandInTrip().flightActive) HandInFlightFallback("master missing");
        else info.ChangeToIdle();
        return true;
    }

    if (bot->GetDistance(flightMaster) > INTERACTION_DISTANCE)
        return MoveFarTo(WorldPosition(flightMaster));

    std::vector<uint32> nodes = data.path;

    botAI->RemoveShapeshift();
    // #843 (MoP-only compensation, AC NewRpgAction.cpp:739-741 `bot->Dismount()`): on this core Unit::Dismount() only
    // clears the mount display and UNIT_FLAG_MOUNT and leaves the SPELL_AURA_MOUNTED aura (Unit.cpp Unit::Dismount;
    // #134), and ActivateTaxiPathTo with a flight master does not remove it (Player.cpp, "taximaster case"). AC's
    // Dismount() drops the aura. Dismount the way CheckMountStateAction does (CMSG_CANCEL_MOUNT_AURA), as on AC.
    if (bot->IsMounted())
    {
        WorldPacket emptyPacket;
        bot->GetSession()->HandleCancelMountAuraOpcode(emptyPacket);
    }

    // Bots have not discovered taxi nodes the way a player would, so learn them from the flight
    // master standing here first (this is what the client does on gossip).
    bot->GetSession()->SendLearnNewTaxiNode(flightMaster);

    if (!bot->ActivateTaxiPathTo(nodes, flightMaster, 0))
    {
        SF_LOG_DEBUG("playerbots", "[New RPG] %s activate taxi path %u (from %u to %u) failed", bot->GetName().c_str(),
                     flightMaster->GetEntry(), nodes.empty() ? 0 : nodes.front(), nodes.empty() ? 0 : nodes.back());
        if (botAI->GetHandInTrip().flightActive)
        {
            if (bot->IsBeingTeleported()) { data.inFlight = true; return true; }
            HandInFlightFallback("taxi refused or fare unavailable");
        }
        else info.ChangeToIdle();
        return true;
    }

    if (info.auctionTripFlight || botAI->GetHandInTrip().flightActive) data.inFlight = true;

    // Upstream logs only the failure; log the success too, so "bots actually take flights" is
    // observable in the server log rather than inferred from the absence of errors.
    SF_LOG_DEBUG("playerbots", "[New RPG] %s boarded taxi at %u: node %u -> %u (%u hops)",
                 bot->GetName().c_str(), flightMaster->GetEntry(), nodes.empty() ? 0 : nodes.front(),
                 nodes.empty() ? 0 : nodes.back(), uint32(nodes.size()));

    return true;
}

void NewRpgTravelFlightAction::ContinueCrossMapTaxi()
{
    if (bot->IsBeingTeleported())
        return;

    if (!bot->movespline->Finalized())
        return;

    MotionMaster* mm = bot->GetMotionMaster();
    if (!mm || mm->GetCurrentMovementGeneratorType() != FLIGHT_MOTION_TYPE)
        return;

    uint32 nextDest = bot->m_taxi.GetTaxiDestination();
    if (!nextDest)
        return;

    // Only act when the next node is on a different map - otherwise the flight generator handles
    // it on its own.
    TaxiNodesEntry const* nextNode = sTaxiNodesStore.LookupEntry(nextDest);
    if (!nextNode || nextNode->map_id == bot->GetMapId())
        return;

    FlightPathMovementGenerator* flight = dynamic_cast<FlightPathMovementGenerator*>(mm->top());
    if (!flight)
        return;

    SF_LOG_DEBUG("playerbots", "[New RPG] %s continuing taxi across map boundary (next node %u on map %u)",
                 bot->GetName().c_str(), nextDest, nextNode->map_id);

    flight->SetCurrentNodeAfterTeleport();

    if (flight->HasArrived())
        return;

    // LoA's TaxiPathNodeList is an indexed Path<> whose element type is TaxiPathNodeEntry const.
    TaxiPathNodeEntry const& node = flight->GetPath()[flight->GetCurrentNode()];
    flight->SkipCurrentNode();

    // #707 (owner log 2026-10-06: Rut'theran -> Exodar, path 2476 crosses map 1 -> 530 at node 6; the bot was left at
    // node 6 in the Veiled Sea for 65 min). AC's worldport ack resumes the SAME flight generator
    // (azerothcore-wotlk Handlers/MovementHandler.cpp:218-224, top()->Initialize), so the flight continues from the node
    // after this one. LoA's ack instead rebuilt the flight from PlayerTaxi's last node index, so this code had to point
    // that index at the node teleported to.
    // PORT: SkyFire's PlayerTaxi has no last node index, and its worldport ack (MovementHandler.cpp, "flight fast
    // teleport case") resumes the same generator like AC, so nothing is set here.

    // Upstream passes TELE_TO_NOT_LEAVE_TAXI because AC's TeleportTo clears the taxi
    // destinations. SkyFire's TeleportTo does not touch taxi state (it has no such flag), and its worldport ack resumes
    // the flight, so no flag is needed here.
    bot->TeleportTo(nextNode->map_id, node.x, node.y, node.z, bot->GetOrientation());
}
