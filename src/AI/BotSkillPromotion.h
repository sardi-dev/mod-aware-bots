/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * The weekly promotion of the skill tiers (ADR 0037 point 5). Every random bot is checked once a week by its real
 * experience, never by its level: the duels it won, the battlegrounds and arena matches it won, the boss kills the core counts
 * for it and the dungeon runs the module saw it finish. The numbers are compared with those saved at its last promotion (or at
 * its first check), and a bot whose experience is clearly beyond the step is raised one tier: casual to good, good to expert.
 * Nothing ever lowers a tier. All of it is behind AiPlayerbot.SkillTiers.Promotion.Enable (default 0).
 *
 * Where the numbers come from: the core keeps criteria progress for every character (the achievement system, saved in
 * characters.character_achievement_progress); the check reads that bot's rows once a week, asynchronously, and folds them with
 * SkillTierPolicy::Gatherer. The rows are what the core loaded at the bot's login, plus what it saved since, so they cost
 * nothing on a tick. The pass runs on the world thread and asks for a few bots at a time, so a first start with hundreds of
 * bots never makes a burst. The rules (thresholds, caps, shares) are SkillTierPolicy.h; this file only reads and writes.
 *
 * Saved values per bot (RandomPlayerbotMgr events, one row each, kept ten years): skill_tier (the promoted tier), skill_check
 * (the time of the last check; its data is the snapshot), skill_clears (finished dungeon runs) and skill_promo (the promotion the
 * bot has not mentioned to a human group yet). None of them holds a name or the guid of a human.
 *
 * Log lines: [TIER] (one per promotion, one weekly summary).
 */

#ifndef _PLAYERBOT_BOTSKILLPROMOTION_H
#define _PLAYERBOT_BOTSKILLPROMOTION_H

#include "Define.h"

class Player;

namespace BotSkillPromotion
{
    // AiPlayerbot.SkillTiers.Promotion.Enable.
    bool Enabled();

    // World thread, from RandomPlayerbotMgr::UpdateAIInternal; throttles itself. Takes in the answers of the reads that came
    // back, finds the bots whose check is due, asks for a few of them and prints the weekly summary.
    void Update();

    // The finished-run counter: a random bot's group has killed the last boss of its dungeon (LfgMannersAction).
    void OnRunFinished(Player* bot);
}

#endif
