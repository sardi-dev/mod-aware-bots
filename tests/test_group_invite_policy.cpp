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

namespace
{
// The bytes SendGroupInviteNotification writes for an invite, rebuilt here: bits first (most significant bit first), then the bytes.
std::string CorePacket(std::string const& realm, std::string const& inviter, std::uint64_t invitedGuid)
{
    std::string bits;
    auto put = [&bits](unsigned value, int count)
    {
        for (int i = count - 1; i >= 0; --i)
            bits.push_back(((value >> i) & 1u) ? '1' : '0');
    };
    auto g = [invitedGuid](int index) { return unsigned((invitedGuid >> (index * 8)) & 0xFF) != 0 ? 1u : 0u; };
    put(unsigned(realm.size()), 8);
    put(0, 8);
    put(g(2), 1);
    put(0, 1);
    put(unsigned(inviter.size()), 6);
    put(g(7), 1);
    put(g(5), 1);
    put(1, 1);  // not in a group
    put(0, 1);
    put(g(1), 1);
    put(1, 1);
    put(1, 1);
    put(0, 22);
    put(g(3), 1);
    put(g(0), 1);
    put(g(4), 1);
    put(g(6), 1);
    while (bits.size() % 8)
        bits.push_back('0');

    std::string out;
    for (std::size_t i = 0; i < bits.size(); i += 8)
        out.push_back(char(std::stoi(bits.substr(i, 8), nullptr, 2)));

    auto byteOf = [&](int index) { if (g(index)) out.push_back(char((invitedGuid >> (index * 8)) & 0xFF)); };
    byteOf(6);
    out += realm;
    byteOf(7);
    byteOf(2);
    byteOf(0);
    out += std::string(16, '\0');
    byteOf(1);
    byteOf(5);
    byteOf(4);
    out += std::string(4, '\0');
    out += inviter;
    byteOf(3);
    out += std::string(4, '\0');
    return out;
}
}  // namespace

TEST(group_invite_the_inviter_field_is_read_from_its_place)
{
    std::string name;
    // A low guid (the high bytes zero, so their bytes are left out), a bigger one, with and without a realm name.
    for (std::uint64_t guid : { 0x0000000000001234ull, 0x0000000000FF1234ull, 0x01000000FFEEDDCCull, 0x0ull })
        for (char const* realm : { "", "Realm" })
        {
            CHECK(GroupInvitePolicy::ReadInviterName(CorePacket(realm, "Leadername", guid), name));
            CHECK(name == "Leadername");
        }
}

TEST(group_invite_a_payload_of_another_shape_is_not_read)
{
    std::string name;
    std::string const good = CorePacket("", "Leadername", 0x1234);
    CHECK(!GroupInvitePolicy::ReadInviterName("", name));
    CHECK(!GroupInvitePolicy::ReadInviterName(good.substr(0, good.size() - 1), name));
    CHECK(!GroupInvitePolicy::ReadInviterName(good + "x", name));
    CHECK(!GroupInvitePolicy::ReadInviterName(Packet("Leadername"), name));
}

TEST(group_invite_the_field_decides_not_a_name_that_only_occurs_in_the_bytes)
{
    // The assistant's name is in the realm field; the inviter is the leader. Searching the bytes would pick the assistant.
    std::vector<Candidate> const candidates = { { 11, "Leadername" }, { 12, "Assistant" } };
    std::string const packet = CorePacket("Assistant", "Leadername", 0x1234);
    CHECK(GroupInvitePolicy::PickInviter(packet, candidates, 11) == 11);
    CHECK(GroupInvitePolicy::PickInviter(CorePacket("", "Assistant", 0x1234), candidates, 11) == 12);
    // A name of the group's leader or assistants only: a stranger in the field gives the fallback, not a name from other bytes.
    CHECK(GroupInvitePolicy::PickInviter(CorePacket("Leadername", "Stranger", 0x1234), candidates, 12) == 12);
    // The whole name must match: "Ann" is not "Anna".
    std::vector<Candidate> const near = { { 21, "Ann" }, { 22, "Anna" } };
    CHECK(GroupInvitePolicy::PickInviter(CorePacket("", "Anna", 0x1234), near, 21) == 22);
    CHECK(GroupInvitePolicy::PickInviter(CorePacket("", "Ann", 0x1234), near, 22) == 21);
}
