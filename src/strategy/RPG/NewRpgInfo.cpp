/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 *
 * Ported from the mod-playerbots module for AzerothCore (Ai/World/Rpg/NewRpgInfo.cpp) into the
 * Legends of Azeroth Pandaria fork.
 */

#include "NewRpgInfo.h"

void NewRpgInfo::ChangeToGoGrind(WorldPosition pos)
{
    startT = getMSTime();
    ++serial;
    data = GoGrind{pos};
}

void NewRpgInfo::ChangeToGoCamp(WorldPosition pos)
{
    startT = getMSTime();
    ++serial;
    data = GoCamp{pos};
}

void NewRpgInfo::ChangeToWanderNpc()
{
    startT = getMSTime();
    ++serial;
    data = WanderNpc{};
}

void NewRpgInfo::ChangeToWanderRandom()
{
    startT = getMSTime();
    ++serial;
    data = WanderRandom{};
}

void NewRpgInfo::ChangeToDoQuest(uint32 questId, Quest const* quest)
{
    startT = getMSTime();
    ++serial;
    DoQuest doQuest;
    doQuest.questId = questId;
    doQuest.quest = quest;
    data = doQuest;
}

void NewRpgInfo::ChangeToTravelFlight(uint32 flightMasterEntry, WorldPosition flightMasterPos, std::vector<uint32> path)
{
    startT = getMSTime();
    ++serial;
    TravelFlight flight;
    flight.flightMasterEntry = flightMasterEntry;
    flight.flightMasterPos = flightMasterPos;
    flight.path = std::move(path);
    flight.inFlight = false;
    data = flight;
}

void NewRpgInfo::ChangeToOutdoorPvp(BotGuid::LowType capturePointSpawnId)
{
    startT = getMSTime();
    ++serial;
    OutdoorPvP pvp;
    pvp.capturePointSpawnId = capturePointSpawnId;
    data = pvp;
}

void NewRpgInfo::ChangeToDoGather()
{
    startT = getMSTime();
    ++serial;
    data = DoGather{};
}

// #201 (#612): AC NewRpgInfo.cpp:104 (ChangeToOutdoorPvp) pattern.
void NewRpgInfo::ChangeToDuelSpot(uint32 spotIndex, bool seeded)
{
    startT = getMSTime();
    ++serial;
    DuelSpot duelSpot;
    duelSpot.spotIndex = spotIndex;
    duelSpot.seeded = seeded;
    data = std::move(duelSpot);
}

void NewRpgInfo::ChangeToRest(uint32 durationMs)
{
    startT = getMSTime();
    ++serial;
    data = Rest{durationMs};
}

void NewRpgInfo::ChangeToIdle()
{
    startT = getMSTime();
    ++serial;
    data = Idle{};
}

void NewRpgInfo::Reset()
{
    data = Idle{};
    startT = getMSTime();
    ++serial;
}

void NewRpgInfo::SetMoveFarTo(WorldPosition pos)
{
    nearestMoveFarDis = FLT_MAX;
    stuckTs = 0;
    stuckAttempts = 0;
    moveFarPos = pos;
    moveFarSerial = serial;
    moveFarProgress = QuestMoveProgress::Watch{};
    moveFarPathType = -1;
    moveFarExit = MoveFarTrace::Exit::None;
    moveFarCalls = 0;
    moveFarStaleResets = 0;
    moveFarStale = StaleMovePolicy::Watch{};
}

NewRpgStatus NewRpgInfo::StatusFromString(std::string const& name)
{
    if (name == "idle")           return RPG_IDLE;
    if (name == "rest")           return RPG_REST;
    if (name == "wander random")  return RPG_WANDER_RANDOM;
    if (name == "wander npc")     return RPG_WANDER_NPC;
    if (name == "go grind")       return RPG_GO_GRIND;
    if (name == "go camp")        return RPG_GO_CAMP;
    if (name == "do quest")       return RPG_DO_QUEST;
    if (name == "travel flight")  return RPG_TRAVEL_FLIGHT;
    if (name == "outdoor pvp")    return RPG_OUTDOOR_PVP;
    if (name == "do gather")      return RPG_DO_GATHER;
    if (name == "duel spot")      return RPG_DUEL_SPOT;  // #201 (#612): AC NewRpgInfo.cpp:55 pattern
    return RPG_STATUS_END;
}

NewRpgStatus NewRpgInfo::GetStatus() const
{
    return std::visit([](auto&& arg) -> NewRpgStatus {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, Idle>) return RPG_IDLE;
        if constexpr (std::is_same_v<T, GoGrind>) return RPG_GO_GRIND;
        if constexpr (std::is_same_v<T, GoCamp>) return RPG_GO_CAMP;
        if constexpr (std::is_same_v<T, WanderNpc>) return RPG_WANDER_NPC;
        if constexpr (std::is_same_v<T, WanderRandom>) return RPG_WANDER_RANDOM;
        if constexpr (std::is_same_v<T, Rest>) return RPG_REST;
        if constexpr (std::is_same_v<T, DoQuest>) return RPG_DO_QUEST;
        if constexpr (std::is_same_v<T, TravelFlight>) return RPG_TRAVEL_FLIGHT;
        if constexpr (std::is_same_v<T, OutdoorPvP>) return RPG_OUTDOOR_PVP;
        if constexpr (std::is_same_v<T, DuelSpot>) return RPG_DUEL_SPOT;  // #201 (#612)
        if constexpr (std::is_same_v<T, DoGather>) return RPG_DO_GATHER;
        return RPG_IDLE;
    }, data);
}

std::string NewRpgInfo::ToString() const
{
    std::stringstream out;
    out << "Status: ";
    std::visit([&out, this](auto&& arg)
    {
        using T = std::decay_t<decltype(arg)>;
        if constexpr (std::is_same_v<T, GoGrind>)
        {
            out << "GO_GRIND";
            out << "\nGrindPos: " << arg.pos.GetMapId() << " " << arg.pos.GetPositionX() << " "
                << arg.pos.GetPositionY() << " " << arg.pos.GetPositionZ();
            out << "\nlastGoGrind: " << startT;
        }
        else if constexpr (std::is_same_v<T, GoCamp>)
        {
            out << "GO_CAMP";
            out << "\nCampPos: " << arg.pos.GetMapId() << " " << arg.pos.GetPositionX() << " "
                << arg.pos.GetPositionY() << " " << arg.pos.GetPositionZ();
            out << "\nlastGoCamp: " << startT;
        }
        else if constexpr (std::is_same_v<T, WanderNpc>)
        {
            out << "WANDER_NPC";
            out << "\nlastWanderNpc: " << startT;
        }
        else if constexpr (std::is_same_v<T, WanderRandom>)
        {
            out << "WANDER_RANDOM";
            out << "\nlastWanderRandom: " << startT;
        }
        else if constexpr (std::is_same_v<T, Idle>)
        {
            out << "IDLE";
        }
        else if constexpr (std::is_same_v<T, Rest>)
        {
            out << "REST";
            out << "\nlastRest: " << startT;
        }
        else if constexpr (std::is_same_v<T, DoQuest>)
        {
            out << "DO_QUEST";
            out << "\nquestId: " << arg.questId;
            // BT-230: a quest clock reading (active ms), not a wall time.
            out << "\nlastReachPOI (quest clock): " << arg.lastReachPOI;
        }
        else if constexpr (std::is_same_v<T, TravelFlight>)
        {
            out << "TRAVEL_FLIGHT";
            out << "\nflightMasterEntry: " << arg.flightMasterEntry;
            out << "\ninFlight: " << arg.inFlight;
        }
        else if constexpr (std::is_same_v<T, OutdoorPvP>)
        {
            out << "OUTDOOR_PVP";
        }
        else if constexpr (std::is_same_v<T, DoGather>)
        {
            out << "DO_GATHER";
            out << "\nnodeSpawnId: " << arg.nodeSpawnId;
            out << "\nvisited: " << arg.visited.size();
        }
        else if constexpr (std::is_same_v<T, DuelSpot>)
        {
            // #201 (#612): "DUEL_SPOT spot=<name>"
            out << "DUEL_SPOT spot="
                << (arg.spotIndex < sPlayerbotAIConfig->duelSpots.size() ? sPlayerbotAIConfig->duelSpots[arg.spotIndex].name
                                                                         : std::string("?"));
        }
        else
            out << "UNKNOWN";
    }, data);
    return out.str();
}
