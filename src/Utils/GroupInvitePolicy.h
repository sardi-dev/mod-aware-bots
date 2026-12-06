/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GROUP_INVITE_POLICY_H
#define AWARE_BOTS_GROUP_INVITE_POLICY_H

#include <cstdint>
#include <string>
#include <vector>

// Who sent a group invite (AcceptInvitationAction.cpp). The core does not keep it: a pending invite knows its group, and the
// group's leader is not always the one who asked (an assistant may invite too). The invite packet the bot receives
// (SMSG_GROUP_INVITE) carries the inviter's name, so the inviter is the leader or assistant whose name stands in the packet. Free
// of game types, so tests/ can run it.
namespace GroupInvitePolicy
{
struct Candidate
{
    std::uint64_t guid = 0;
    std::string name;
};

// The candidate (the leader and the assistants of the group) whose name occurs in the packet's bytes; of several the longest name,
// which is the right one because a name that is part of another can only occur inside the longer one's packet. `fallback` (the
// group's leader) when the packet is empty or no name occurs.
inline std::uint64_t PickInviter(std::string const& payload, std::vector<Candidate> const& candidates, std::uint64_t fallback)
{
    std::uint64_t picked = fallback;
    std::size_t longest = 0;
    for (Candidate const& candidate : candidates)
        if (candidate.name.size() > longest && payload.find(candidate.name) != std::string::npos)
        {
            picked = candidate.guid;
            longest = candidate.name.size();
        }

    return picked;
}
}  // namespace GroupInvitePolicy

#endif
