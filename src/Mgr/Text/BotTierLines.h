/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * The hidden tier hints (ADR 0037 point 3): a bot's skill tier shows in the way it talks, never in a command or a label. A
 * bot that joins a group with a human greets from a pool of its tier (a casual bot says it is still learning), a bot that
 * accepts a human's duel pre-justifies a defeat (casual and good bots; an expert says nothing), cheers or gloats mildly on a
 * win and takes a loss gracefully or with an excuse, and a bot that was promoted says so at the next human group. Battlegrounds
 * and arenas get no hints.
 *
 * This is a thin layer over the existing voice: the greeting goes through BotVoice::Say (its chattiness roll, its cooldowns and
 * its recent-line memory, in the two places a bot greets: AcceptInvitationAction and the finder manners), the duel lines through
 * BotVoice::SayOpen. The pools are the text table rows `tier_<moment>_<tier>` (sql/playerbots/updates/db_playerbots/
 * 2026_12_06_00.sql) with the same lines in code (Utils/TierLinesText.h). The rules are Utils/TierLinesPolicy.h.
 *
 * Config: AiPlayerbot.SkillTiers.Lines.Enable (default 0). With it on, the bots that have a tier own their duel chat against a
 * human, so the AI layer's canned duel lines (AiChat) stay out and a duel never produces two lines.
 */

#ifndef _PLAYERBOT_BOTTIERLINES_H
#define _PLAYERBOT_BOTTIERLINES_H

#include "Define.h"

#include <string>

class Player;
class PlayerbotAI;

namespace BotTierLines
{
    // AiPlayerbot.SkillTiers.Lines.Enable.
    bool Enabled();

    struct Greeting
    {
        std::string key;       // the text table name of the pool
        std::string fallback;  // one line of the pool in code
        bool promotion = false;
        uint32 chancePercent = 0;
    };

    // The greeting of a random bot that has just joined a group with a human, in place of its plain greeting. False when the
    // tier lines are off, the voice is off, the bot has no tier or stands in a battleground or arena (the caller then greets as
    // before). `rolledAlready`: the caller made the join roll itself (the finder manners plan their hello once), so only the
    // personality's chattiness is left. A pending promotion takes the place of the normal greeting and skips the roll.
    bool GreetingFor(PlayerbotAI* botAI, bool rolledAlready, Greeting& greeting);

    // Says it (BotVoice::Say, party chat); false when it was not said (a roll, a gap). A promotion line has no roll but the voice's
    // gaps hold it back; its pending note is chosen only while a player is in the group and cleared only after the line went out,
    // so a group that ends first leaves it for the next one.
    bool SayGreeting(PlayerbotAI* botAI, Greeting const& greeting);

    // This bot has a promotion it has not mentioned yet and a player is in its group (the finder manners then plan their hello for
    // sure and keep trying until it is said).
    bool PromotionPending(Player* bot);

    // A promotion greeting that could not be said at once (the voice's gaps) is tried again for a while, on the world thread
    // (RandomPlayerbotMgr::UpdateAIInternal calls Update); the note stays pending until it is actually said.
    void RetryGreeting(PlayerbotAI* botAI);
    void Update();

    // The bot accepted `challenger`'s duel (AcceptDuelAction). True when the tier lines own the duel chat of this event, said
    // or deliberately silent, so the AI layer stays out; false leaves it as it was.
    bool OnDuelAnswered(Player* bot, Player* challenger, bool accepted);

    // A duel between a bot and a human was decided (PlayerScript::OnDuelEnd). Same meaning of the result.
    bool OnDuelEnd(Player* winner, Player* loser, bool decided);
}

#endif
