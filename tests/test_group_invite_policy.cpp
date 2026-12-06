/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "GroupInvitePolicy.h"
#include "TestHarness.h"

using GroupInvitePolicy::Candidate;

namespace
{
// A packet-like byte string: binary bytes around the name, as in SMSG_GROUP_INVITE.
std::string Packet(std::string const& name)
{
    return std::string("\x12\x00\x7f\xff", 4) + name + std::string("\x00\x00\x00\x00", 4);
}
}  // namespace

TEST(group_invite_the_leader_is_the_inviter_when_its_name_is_in_the_packet)
{
    std::vector<Candidate> const candidates = { { 11, "Leadername" }, { 12, "Assistant" } };
    CHECK(GroupInvitePolicy::PickInviter(Packet("Leadername"), candidates, 11) == 11);
}

TEST(group_invite_an_assistant_who_invited_is_the_inviter_not_the_leader)
{
    std::vector<Candidate> const candidates = { { 11, "Leadername" }, { 12, "Assistant" } };
    CHECK(GroupInvitePolicy::PickInviter(Packet("Assistant"), candidates, 11) == 12);
}

TEST(group_invite_a_name_inside_another_name_does_not_win)
{
    std::vector<Candidate> const candidates = { { 21, "Ann" }, { 22, "Anna" } };
    CHECK(GroupInvitePolicy::PickInviter(Packet("Anna"), candidates, 21) == 22);
    CHECK(GroupInvitePolicy::PickInviter(Packet("Ann"), candidates, 22) == 21);
}

TEST(group_invite_without_a_packet_or_a_name_the_fallback_is_the_leader)
{
    std::vector<Candidate> const candidates = { { 11, "Leadername" }, { 12, "Assistant" } };
    CHECK(GroupInvitePolicy::PickInviter("", candidates, 11) == 11);
    CHECK(GroupInvitePolicy::PickInviter(Packet("Stranger"), candidates, 11) == 11);
    CHECK(GroupInvitePolicy::PickInviter(Packet("Assistant"), {}, 11) == 11);
    CHECK(GroupInvitePolicy::PickInviter(Packet("x"), { { 5, "" } }, 11) == 11);
}
