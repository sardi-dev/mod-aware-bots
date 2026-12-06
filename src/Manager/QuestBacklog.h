/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * When a random bot's log first showed a quest complete (Utils/QuestBacklogPolicy.h). Kept in the bot's persisted event
 * values, one row per completed quest ("quest_done_<id>", the unix time), so a restart does not restart the clock; the
 * row goes when the quest is accepted again, handed in or dropped.
 */

#ifndef MOD_AWARE_BOTS_QUESTBACKLOG_H
#define MOD_AWARE_BOTS_QUESTBACKLOG_H

#include "Define.h"

class Player;

namespace QuestBacklog
{
    // AiPlayerbot.QuestBacklog.Enable.
    bool Enabled();

    // Unix time the quest was first seen complete, or 0 (not stamped, expired, or not a random bot).
    uint32 SinceOf(Player* bot, uint32 questId);

    // The stamp of a quest the log shows complete: written now when there is none yet. 0 for a bot that is not random.
    uint32 Stamp(Player* bot, uint32 questId);

    // Forgets the stamp (the quest is handed in, dropped or taken anew), its row and its cache entry. Does nothing with the
    // switch off or when there is none.
    void Clear(Player* bot, uint32 questId);
}

#endif
