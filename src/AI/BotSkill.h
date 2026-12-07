/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef _PLAYERBOT_BOTSKILL_H
#define _PLAYERBOT_BOTSKILL_H

#include "BotSkillMath.h"
#include "Define.h"

class Player;

// Skill tiers of the random bots (owner, 2026-11-10): a few play perfectly, most play well, some are casual, in the
// world and in the owner's own groups alike. The tier adds a reaction delay to every decision and tells a class
// strategy which lines of its class sheet the bot uses. A bot starts at the tier its guid gives it and can be promoted
// (ADR 0037, BotSkillPromotion.h), never lowered: the tier it plays at is the better of the two, kept on its PlayerbotAI
// after the first ask, so TierOf costs the same on every one of its calls. Alt bots are left as they are; battlegrounds play the tiers too
// (BT-153, owner 2026-11-12); in a match of the arena ladder (Arena/ArenaLadder.h) a bot plays at its team's tier
// (BT-154), other arena bots are left as they are.
namespace BotSkill
{
    BotSkillMath::Tier TierOf(Player* bot);

    // ADR 0037 point 4: false for a casual bot asked to fill a tank or healer role (its own, or the spec it would switch to)
    // in a group made for a human, while AiPlayerbot.SkillTiers.OwnerGroupRoles.Enable is on (default). Damage dealers are
    // never held back. The finder fill (LfgFill.cpp) and the groups the bots form by hand (BotLfm.cpp) ask it.
    bool MayFillGroupRole(Player* bot, bool tankOrHealer);

    // AiPlayerbot.SkillTiers.OwnerGroupRoles.Enable.
    bool OwnerGroupRolesEnabled();

    // The three questions of the other places that apply the rule (OwnerGroupRolePolicy.h with the switch and the bot's tier):
    // does this bot turn down a player's invite from inside a dungeon, may it be recruited by a party that a player is in or has
    // been asked to, must it step aside now that a player is in its party.
    bool TurnsDownInvite(Player* bot, bool inviterInDungeon, bool tankOrHealer);
    bool MayBeRecruited(Player* bot, bool playerServed, bool tankOrHealer);
    bool StepsAsideForPlayer(Player* bot, bool isLeader, bool tankOrHealer);

    // True when this bot has a tier at all: a random bot outside an arena, with the tiers on. An alt bot has none.
    bool HasTier(Player* bot);

    // The configured share of experts, in percent (the promotion check keeps the experts near it).
    uint32 ExpertSharePercent();

    // The tier a bot of this guid starts at, with the configured shares.
    BotSkillMath::Tier SeededTierOf(uint32 guidLow);

    // Raises the tier a random bot plays at to `to`: saved with the bot (long lived) and in force at once. False (and
    // nothing changes) when `to` is not above its current tier or the bot has no tier.
    bool Promote(Player* bot, BotSkillMath::Tier to);

    // True when a bot of this tier plays a class sheet line marked for `line` (core lines are CASUAL).
    bool Uses(Player* bot, BotSkillMath::Tier line);

    // The extra time this bot takes before its next decision, in milliseconds (0 for an expert at the defaults).
    uint32 ExtraReactionMs(Player* bot);

    // ADR 0037 phase 2, step 1 (AiPlayerbot.SkillTiers.Mistakes.Enable, default off): true when this good or casual bot
    // lets this cast of a monster in a PvE group go by, as a person sometimes does (SkillMistakePolicy.h: good 3 percent,
    // casual 12 percent of casts, expert never). The same cast gives the same answer to the trigger and the action; the
    // next cast is rolled again. Solo, PvP and duel interrupts are never missed.
    bool MissesInterrupt(Player* bot, Unit* caster);
}

#endif
