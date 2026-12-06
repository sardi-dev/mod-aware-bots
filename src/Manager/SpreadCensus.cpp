/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * BT-824: where the players stand, and the weighted picks of the travel code. See SpreadCensus.h.
 */

#include "SpreadCensus.h"

#include "Config.h"
#include "GridDefines.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Timer.h"
#include "Util.h"
#include "WorldSession.h"

#include <algorithm>
#include <mutex>

namespace
{
    // The grids a bot sits in change over minutes, so a few seconds old census loses nothing.
    uint32 const REFRESH_MS = 5000;

    std::mutex sCurrentLock;
    std::shared_ptr<SpreadWeight::Census const> sCurrent = std::make_shared<SpreadWeight::Census const>();

    // World thread only.
    bool sBuilt = false;
    uint32 sBuiltMs = 0;

    // Whether anything reads the census: the travel picks, or the placement's look at the humans online.
    bool Needed(SpreadWeight::Settings const& settings)
    {
        return settings.travelEnabled || (settings.enabled && settings.protectHumanLevels > 0);
    }

    double RandomUnit()
    {
        return double(urand(0, 999999)) / 1000000.0;
    }
}

namespace SpreadCensus
{
    SpreadWeight::Settings const& Settings()
    {
        static SpreadWeight::Settings const settings = []
        {
            SpreadWeight::Settings value;
            value.enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.SpreadWeighting.Enable", true);
            value.occupiedBonus = double(sConfigMgr->GetIntDefault("AiPlayerbot.SpreadWeighting.OccupiedBonusPercent", 100)) / 100.0;
            value.protectMinLevel = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.SpreadWeighting.ProtectMinLevel", 55));
            value.protectMaxLevel = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.SpreadWeighting.ProtectMaxLevel", 65));
            value.travelEnabled = sConfigMgr->GetBoolDefault("AiPlayerbot.SpreadWeighting.Travel.Enable", false);
            value.travelBonus = double(std::max(0, sConfigMgr->GetIntDefault("AiPlayerbot.SpreadWeighting.Travel.BonusPercent", 50))) / 100.0;
            value.protectHumanLevels = uint32(std::clamp(sConfigMgr->GetIntDefault("AiPlayerbot.SpreadWeighting.ProtectHumanLevels", 0), 0, 40));
            return value;
        }();
        return settings;
    }

    uint64 GridKey(uint32 mapId, float x, float y)
    {
        GridCoord const grid = Skyfire::ComputeGridCoord(x, y);
        return SpreadWeight::GridKey(mapId, grid.x_coord, grid.y_coord);
    }

    std::shared_ptr<SpreadWeight::Census const> Current()
    {
        std::lock_guard<std::mutex> guard(sCurrentLock);
        return sCurrent;
    }

    std::vector<uint32> HumanLevels()
    {
        if (!Settings().protectHumanLevels)
            return {};

        return Current()->HumanLevels();
    }

    void Update()
    {
        SpreadWeight::Settings const& settings = Settings();
        if (!Needed(settings))
            return;

        uint32 const now = getMSTime();
        if (!SpreadWeight::RefreshDue(sBuilt, now, sBuiltMs, REFRESH_MS))
            return;

        auto census = std::make_shared<SpreadWeight::Census>();
        {
            SF_SHARED_GUARD readGuard(*HashMapHolder<Player>::GetLock());
            for (auto const& entry : ObjectAccessor::GetPlayers())
            {
                Player* player = entry.second;
                if (!player || !player->IsInWorld())
                    continue;

                census->AddPlayer(GridKey(player->GetMapId(), player->GetPositionX(), player->GetPositionY()), player->GetZoneId());

                WorldSession* session = player->GetSession();
                if (session && !session->IsBot())
                    census->AddHuman(player->getLevel());
            }
        }

        {
            std::lock_guard<std::mutex> guard(sCurrentLock);
            sCurrent = std::move(census);
        }
        sBuilt = true;
        sBuiltMs = now;
    }

    std::size_t PickLocation(Player* bot, std::vector<WorldLocation> const& locs, bool cityDraw)
    {
        SpreadWeight::Settings const& settings = Settings();
        // Not weighted: the draw is the one the callers made before (the same call, so the switch off changes nothing).
        if (locs.size() < 2 || !settings.travelEnabled || cityDraw)
            return locs.empty() ? 0 : urand(0, locs.size() - 1);

        std::shared_ptr<SpreadWeight::Census const> const census = Current();
        uint32 const level = bot->getLevel();
        if (!SpreadWeight::TravelApplies(settings, cityDraw, level, level, census->HumanLevels()))
            return urand(0, locs.size() - 1);

        uint64 const here = GridKey(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY());
        std::vector<double> weights(locs.size());
        for (std::size_t i = 0; i < locs.size(); ++i)
        {
            uint64 const key = GridKey(locs[i].GetMapId(), locs[i].GetPositionX(), locs[i].GetPositionY());
            weights[i] = SpreadWeight::TravelWeight(settings, SpreadWeight::OthersHere(census->InGrid(key), key == here));
        }

        return SpreadWeight::PickIndex(weights, RandomUnit());
    }

    std::size_t PickZone(Player* bot, std::vector<uint32> const& zones,
                         std::vector<std::pair<uint32, uint32>> const& brackets, bool cityDraw)
    {
        SpreadWeight::Settings const& settings = Settings();
        if (zones.size() < 2 || zones.size() != brackets.size() || !settings.travelEnabled || cityDraw)
            return zones.empty() ? 0 : urand(0, zones.size() - 1);

        std::shared_ptr<SpreadWeight::Census const> const census = Current();
        uint32 const here = bot->GetZoneId();
        std::vector<double> weights(zones.size(), 1.0);
        std::vector<bool> protectedZones(zones.size(), true);
        bool any = false;
        for (std::size_t i = 0; i < zones.size(); ++i)
        {
            // Protected zones keep their original share of the draw.
            if (!SpreadWeight::TravelApplies(settings, false, brackets[i].first, brackets[i].second, census->HumanLevels()))
                continue;

            protectedZones[i] = false;
            weights[i] = SpreadWeight::TravelWeight(settings, SpreadWeight::OthersHere(census->InZone(zones[i]), zones[i] == here));
            any = true;
        }

        return any ? SpreadWeight::PickIndex(SpreadWeight::PreserveProtectedShare(weights, protectedZones), RandomUnit())
                   : urand(0, zones.size() - 1);
    }
}
