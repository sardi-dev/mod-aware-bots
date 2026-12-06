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
    sRandomPlayerbotMgr->SetValue(bot, key, now);
    return now;
}

void QuestBacklog::Clear(Player* bot, uint32 questId)
{
    // With the switch off nothing is stamped, so nothing is looked up on every quest event of every bot.
    if (Enabled() && RandomBot(bot))
        sRandomPlayerbotMgr->ClearValue(bot, KeyOf(questId));
}
