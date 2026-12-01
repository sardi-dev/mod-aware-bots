/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * BT-780 (ADR 0016 and 0017): a random bot with Enchanting disenchants the gear it owns and has no use for, like a player who
 * keeps his dust: the items are those the vendor trip would sell anyway (BotSale::SelectItemsToSell, every protection of that
 * trip applied), soulbound or uncommon, within what the Disenchant spell lets the bot's skill do. The dust goes into its bags
 * and feeds its recipes or the auction house. The rules are in Utils/DisenchantPolicy.h.
 */

#ifndef MOD_AWARE_BOTS_BOTDISENCHANT_H
#define MOD_AWARE_BOTS_BOTDISENCHANT_H

#include "Action.h"
#include "Define.h"

class Item;
class Player;
class PlayerbotAI;

namespace BotDisenchant
{
    // AiPlayerbot.RandomBotsDisenchant (default 0).
    bool Enabled();

    // The bot has loot of a disenchanted item open (the cast finished): take it.
    bool LootOpen(Player* bot);

    // The next item to disenchant, or nullptr: the bot is a random bot with Enchanting, its run and look pace allow it, and
    // an item of its bags passes DisenchantPolicy::Worth. Kept per bot for a moment.
    Item* FindCandidate(PlayerbotAI* botAI, Player* bot);

    // The cast went out (or did not): counts toward the run.
    void NoteCast(Player* bot, bool started);

    // The loot was taken: counts what the dust gave.
    void NoteLoot(Player* bot, uint32 items);
}

class DisenchantJunkAction : public Action
{
public:
    DisenchantJunkAction(PlayerbotAI* botAI) : Action(botAI, "disenchant junk") {}

    bool Execute(Event event) override;
};

#endif
