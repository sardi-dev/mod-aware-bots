/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_BOT_LFM_POLICY_H
#define AWARE_BOTS_BOT_LFM_POLICY_H

#include <cstdint>

// Small decisions of the parties the bots form by hand (Manager/BotLfm.cpp), free of game types so that tests/ can run them.
namespace BotLfmPolicy
{
// A player who asked to join may ask again after `retrySeconds`. The check is made against the time of the previous request,
// before the new request is written down: written first, every request would find itself 0 seconds old and be refused (the bug of
// the first version, where every player who asked to join a recruiting party got "I can't take you for this one").
constexpr bool RetryOpen(bool askedBefore, std::int64_t previousAt, std::int64_t now, std::int64_t retrySeconds)
{
    return !askedBefore || now - previousAt >= retrySeconds;
}

// A player counts as involved in a party (and its recruits follow the owner-group rule) only when it is a member or holds an invite
// that was sent a moment ago. A request that was refused or found the party full involves nobody.
constexpr bool PlayerInvolved(bool memberOfGroup, bool inviteHeld, std::int64_t invitedAt, std::int64_t now,
                              std::int64_t inviteWindowSeconds)
{
    return memberOfGroup || (inviteHeld && now >= invitedAt && now - invitedAt < inviteWindowSeconds);
}

// A casual tank or healer may be taken out of the party only while it recruits and stands where the party gathers: never inside an
// instance, never in combat, never on another map than the party's staging place (the leader's).
constexpr bool MayStepOut(bool inInstance, bool inCombat, bool onLeadersMap)
{
    return !inInstance && !inCombat && onLeadersMap;
}

enum class Finish : std::uint8_t
{
    Go,             // the recruiting may end
    WaitForRelease, // a player is in the group and a casual tank or healer is still in it: wait, it is released on a coming pass
    RefuseInvited   // a player was invited but is not in yet and a casual tank or healer is in the group: the invite is withdrawn
};

// What to do at the end of the recruiting. After it the group walks to the dungeon and nobody is taken out of it mid-run, so a
// party that still holds a casual tank or healer takes no player: one in the group makes the party wait, one invited is refused.
constexpr Finish AtFinish(bool playerInGroup, bool playerInvited, std::uint32_t casualRolesInGroup)
{
    if (!casualRolesInGroup)
        return Finish::Go;

    return playerInGroup ? Finish::WaitForRelease : playerInvited ? Finish::RefuseInvited : Finish::Go;
}
}  // namespace BotLfmPolicy

#endif
