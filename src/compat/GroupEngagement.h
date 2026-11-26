#ifndef MOD_AWARE_BOTS_COMPAT_GROUP_ENGAGEMENT_H
#define MOD_AWARE_BOTS_COMPAT_GROUP_ENGAGEMENT_H

#include "BotWorld.h"
#include "Group.h"
#include "GroupEngagementPolicy.h"
#include "Player.h"

// The bot itself is the only member when it has no group. Combat references include victim and threat list entries.
inline bool IsEngagedWithGroup(Unit* target, Player* bot)
{
    if (!target || !bot)
        return false;

    BotCombatManager combat(target);
    Group* group = bot->GetGroup();
    if (!group)
        return combat.IsInCombatWith(bot);

    return GroupEngagementPolicy::AnyMemberEngaged(group->GetFirstMember(),
        [](GroupReference* ref) { return ref->next(); },
        [&combat](GroupReference* ref) { return combat.IsInCombatWith(ref->GetSource()); });
}

#endif
