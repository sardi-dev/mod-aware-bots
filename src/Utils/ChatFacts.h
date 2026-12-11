/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_CHAT_FACTS_H
#define AWARE_BOTS_CHAT_FACTS_H

#include "AiChatPolicy.h"
#include "PlaystylePolicy.h"

namespace ChatFacts
{
constexpr size_t MAX_ACTIVITY_BYTES = 96;
constexpr size_t MAX_ITEM_BYTES = 48;
constexpr size_t MAX_ITEMS = 4;

enum class Place { Outdoors, Dungeon, Raid, Battleground, Arena };

inline std::string Activity(int status, std::string_view questTitle, Place place)
{
    switch (place)
    {
        case Place::Arena: return "in an arena";
        case Place::Battleground: return "in a battleground";
        case Place::Raid: return "in a raid";
        case Place::Dungeon: return "in a dungeon";
        case Place::Outdoors: break;
    }

    using PlaystylePolicy::Activity;
    Activity activity;
    if (!PlaystylePolicy::ActivityOfStatus(status, activity))
        return status == 0 ? "hanging around" : "";

    switch (activity)
    {
        case Activity::DoQuest:
            if (questTitle.empty())
                return "working on a quest";
            return AiChatPolicy::TruncateUtf8("working on the quest " + std::string(questTitle), MAX_ACTIVITY_BYTES);
        case Activity::GoGrind: return "looking for creatures to fight";
        case Activity::GoCamp: return "heading to camp";
        case Activity::WanderNpc: return "visiting someone nearby";
        case Activity::WanderRandom: return "wandering around";
        case Activity::Rest: return "taking a break";
        case Activity::TravelFlight: return "travelling by flight path";
        case Activity::OutdoorPvp: return "taking part in outdoor PvP";
        case Activity::DuelSpot: return "looking for a duel";
        case Activity::DoGather: return "looking for gathering nodes";
        default: return {};
    }
}
}

#endif
