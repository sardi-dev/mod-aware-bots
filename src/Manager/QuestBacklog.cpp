/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "QuestBacklog.h"

#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "QuestBacklogPolicy.h"
#include "RandomPlayerbotMgr.h"

#include <ctime>
#include <string>

namespace
{
    // Two weeks: longer than any sane AbandonDays, short enough that stamps of quests the bot lost track of go away.
    uint32 const STAMP_LIFETIME_SECONDS = 14 * 24 * 3600;

    std::string KeyOf(uint32 questId)
    {
        return std::string(QuestBacklogPolicy::KeyPrefix()) + std::to_string(questId);
    }

    bool RandomBot(Player* bot)
    {
        return bot && sRandomPlayerbotMgr->IsRandomBot(bot);
    }
}

bool QuestBacklog::Enabled()
{
    return sPlayerbotAIConfig->questBacklogEnable;
}

uint32 QuestBacklog::SinceOf(Player* bot, uint32 questId)
{
    return RandomBot(bot) ? sRandomPlayerbotMgr->GetValue(bot, KeyOf(questId)) : 0;
}

uint32 QuestBacklog::Stamp(Player* bot, uint32 questId)
{
    if (!RandomBot(bot))
        return 0;

    std::string const key = KeyOf(questId);
    if (uint32 const since = sRandomPlayerbotMgr->GetValue(bot, key))
        return since;

    uint32 const now = uint32(std::time(nullptr));
    // SetValue would keep the stamp only for MaxRandomBotInWorldTime (8 h by default), so it would restart before the
    // flight-wait cap or the stale drop ever matured: keep it as long as the stamps are meant to live.
    sRandomPlayerbotMgr->SetValueFor(bot, key, now, STAMP_LIFETIME_SECONDS);
    return now;
}

void QuestBacklog::Clear(Player* bot, uint32 questId)
{
    // Only with the switch on: with it off no stamp is written, and a lookup on every quest event of every bot is
    // not worth it (a stamp left from an earlier run expires within its two-week life).
    if (Enabled() && RandomBot(bot))
        sRandomPlayerbotMgr->ClearValue(bot, KeyOf(questId));
}
