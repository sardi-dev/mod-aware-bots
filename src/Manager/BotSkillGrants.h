/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * BT-810: asks the core for the spells a profession grants with its skill value when a random bot's value has passed an unlock
 * threshold since the last ask (SkillGrantPolicy.h). The core does it at login and when a skill row is added, not when a value
 * rises while the bot is online.
 */

#ifndef _PLAYERBOT_BOTSKILLGRANTS_H
#define _PLAYERBOT_BOTSKILLGRANTS_H

#include "Define.h"

class Player;

namespace BotSkillGrants
{
    // Cheap when nothing changed: one lookup and a short walk over the skill's thresholds. For a random bot with the skill only.
    void Ensure(Player* bot, uint32 skill);

    // The crafting skills, Cooking, First Aid and Mining (smelting) of a bot that has them.
    void EnsureCraftSkills(Player* bot);
}

#endif
