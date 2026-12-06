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
}  // namespace OwnerGroupRolePolicy

#endif
