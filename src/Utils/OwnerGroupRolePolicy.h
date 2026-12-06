/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_OWNER_GROUP_ROLE_POLICY_H
#define AWARE_BOTS_OWNER_GROUP_ROLE_POLICY_H

#include "BotSkillMath.h"

// Which bots may fill a role in a group made for a human (ADR 0037 point 4): the dungeon finder fill and the groups the bots
// form by hand take their tanks and healers from the good and expert bots only; damage dealers keep the natural mix. A
// casual tank or healer plays slowly enough to read as lag, and a group that needs one dependable bot in that role cannot
// afford it. Free of game types, so tests/ can run it.
namespace OwnerGroupRolePolicy
{
using BotSkillMath::Tier;

// `ruleOn` is AiPlayerbot.SkillTiers.OwnerGroupRoles.Enable; `tankOrHealer` says the bot would play one of those two roles
// in this group (its own role, or the spec it would switch to).
constexpr bool MayFill(bool ruleOn, bool tankOrHealer, Tier tier)
{
    return !ruleOn || !tankOrHealer || tier != Tier::CASUAL;
}

// A player asks a bot into a group by an invite or a join request. Only an ask made inside a dungeon or raid has a dungeon role in
// mind; an invite in the open world stays as it is, whatever the bot's tier.
constexpr bool TurnsDownInvite(bool ruleOn, bool inviterInDungeon, bool tankOrHealer, Tier tier)
{
    return inviterInDungeon && !MayFill(ruleOn, tankOrHealer, tier);
}

// Bots recruit for a party of their own (BotLfm): a party of bots only is left as it was, and once a player is in it or being
// invited its recruits follow the rule above.
constexpr bool MayRecruit(bool ruleOn, bool playerServed, bool tankOrHealer, Tier tier)
{
    return !playerServed || MayFill(ruleOn, tankOrHealer, tier);
}

// A player is in the party: a casual tank or healer that is not its leader steps aside. The leader cannot (the party is its own),
// so a party led by one takes no player (the same MayFill, asked for the leader).
constexpr bool StepsAside(bool ruleOn, bool playerInParty, bool isLeader, bool tankOrHealer, Tier tier)
{
    return playerInParty && !isLeader && !MayFill(ruleOn, tankOrHealer, tier);
}
}  // namespace OwnerGroupRolePolicy

#endif
