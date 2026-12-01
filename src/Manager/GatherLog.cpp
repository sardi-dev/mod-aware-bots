/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "GatherLog.h"

#include "BotSkillGrants.h"
#include "Config.h"
#include "Log.h"
#include "Player.h"
#include "RandomPlayerbotMgr.h"

#include <ctime>
#include <mutex>
#include <unordered_map>

namespace
{
    std::mutex sLock;
    GatherSummaryPolicy::Window sWindow;
    uint32 sWindowStart = 0;
    // The skill value seen at each bot's last gather, by bot and gathering skill, to count the points between two gathers.
    std::unordered_map<uint64, uint16> sLastValue;

    uint32 WindowSeconds()
    {
        static uint32 const seconds = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.GatherSummarySeconds",
                                                                       int32(GatherSummaryPolicy::DEFAULT_WINDOW_SECONDS)));
        return seconds;
    }
}

void GatherLog::Count(Player* bot, GatherSummaryPolicy::Kind kind)
{
    if (!bot || !sRandomPlayerbotMgr->IsRandomBot(bot))
        return;

    uint32 const skill = GatherSummaryPolicy::SkillOf(kind);
    // BT-810: a gather may have raised the skill past the value at which the profession grants another spell.
    BotSkillGrants::Ensure(bot, skill);
    if (!WindowSeconds())
        return;

    uint16 const value = bot->GetPureSkillValue(skill);
    uint64 const key = (uint64(bot->GetGUIDLow()) << 16) | skill;

    std::lock_guard<std::mutex> guard(sLock);
    auto const itr = sLastValue.find(key);
    uint32 const gained = GatherSummaryPolicy::SkillGain(itr != sLastValue.end(), itr != sLastValue.end() ? itr->second : 0, value);
    sLastValue[key] = value;
    sWindow.Record(kind, bot->GetGUIDLow(), gained);
}

void GatherLog::Update()
{
    uint32 const seconds = WindowSeconds();
    if (!seconds)
        return;

    uint32 const now = uint32(time(nullptr));
    std::lock_guard<std::mutex> guard(sLock);
    if (!sWindowStart)
    {
        sWindowStart = now;
        return;
    }
    if (!GatherSummaryPolicy::WindowDue(seconds, sWindowStart, now))
        return;

    SF_LOG_INFO("playerbots", "%s", GatherSummaryPolicy::Line(sWindow, now >= sWindowStart ? now - sWindowStart : seconds).c_str());
    sWindow = GatherSummaryPolicy::Window();
    sWindowStart = now;
}
