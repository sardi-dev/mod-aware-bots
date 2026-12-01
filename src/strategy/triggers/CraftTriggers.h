/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * The trigger for alt bots that craft their gear upgrades like a player (BotCrafting.h).
 */

#ifndef MOD_AWARE_BOTS_CRAFTTRIGGERS_H
#define MOD_AWARE_BOTS_CRAFTTRIGGERS_H

#include "Trigger.h"

// A known recipe makes a gear upgrade for the bot's spec, and the bot has what it needs to make it here.
class CraftableUpgradeTrigger : public Trigger
{
public:
    CraftableUpgradeTrigger(PlayerbotAI* botAI) : Trigger(botAI, "craftable upgrade") {}

    bool IsActive() override;
};

// BT-776: a random bot on its crafting visit stands where a recipe it knows can be made, with the reagents, and the recipe
// still gives a skill point.
class CraftableSkillTrigger : public Trigger
{
public:
    CraftableSkillTrigger(PlayerbotAI* botAI) : Trigger(botAI, "craftable skill") {}

    bool IsActive() override;
};

// BT-780: a random bot with Enchanting has gear it would sell anyway that it may disenchant, or the loot of one is open.
class DisenchantJunkTrigger : public Trigger
{
public:
    DisenchantJunkTrigger(PlayerbotAI* botAI) : Trigger(botAI, "junk to disenchant") {}

    bool IsActive() override;
};

#endif
