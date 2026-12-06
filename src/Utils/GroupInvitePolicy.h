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

// The inviter's name in an SMSG_GROUP_INVITE payload, read from its field. The core writes (WorldSession::SendGroupInviteNotification)
// 57 bits (the realm name length in 8, 8 zero bits, a flag per byte of the invited guid, the inviter name length in 6, a few fixed
// bits and a 22 bit counter, then padding to 8 bytes) and then the bytes: guid bytes that are not zero, the realm name, 16 fixed
// bytes, the inviter name, one more guid byte and four fixed bytes. The position of the name follows from the flags, and the whole
// length must match, so a payload of another shape is refused. False when the payload does not have that shape.
inline bool ReadInviterName(std::string const& payload, std::string& name)
{
    constexpr std::size_t HEADER_BYTES = 8;
    if (payload.size() < HEADER_BYTES)
        return false;

    auto bit = [&payload](std::size_t index) -> unsigned
    { return (static_cast<unsigned char>(payload[index / 8]) >> (7 - index % 8)) & 1u; };
    auto bits = [&bit](std::size_t first, std::size_t count) -> unsigned
    {
        unsigned value = 0;
        for (std::size_t i = 0; i < count; ++i)
            value = (value << 1) | bit(first + i);
        return value;
    };

    unsigned const realmLength = bits(0, 8);
    unsigned const nameLength = bits(18, 6);
    unsigned const guid2 = bit(16), guid7 = bit(24), guid5 = bit(25), guid1 = bit(28), guid3 = bit(53), guid0 = bit(54),
                   guid4 = bit(55), guid6 = bit(56);
    if (!nameLength)
        return false;

    // guid[6], the realm name, guid[7], [2], [0], 8 + 4 + 4 fixed bytes, guid[1], [5], [4], 4 fixed bytes, then the name.
    std::size_t const nameAt = HEADER_BYTES + guid6 + realmLength + guid7 + guid2 + guid0 + 16 + guid1 + guid5 + guid4 + 4;
    std::size_t const total = nameAt + nameLength + guid3 + 4;
    if (payload.size() != total)
        return false;

    name = payload.substr(nameAt, nameLength);
    return true;
}

// The candidate (the leader and the assistants of the group) who sent the invite: the one whose name is the packet's inviter field.
// When the payload is not of the known shape, the candidate whose name occurs in its bytes, the longest of several (a name that is
// part of another can only occur inside the longer one's packet). `fallback` (the group's leader) when the packet is empty, the
// field names nobody of the group, or no name occurs.
inline std::uint64_t PickInviter(std::string const& payload, std::vector<Candidate> const& candidates, std::uint64_t fallback)
{
    std::string field;
    if (ReadInviterName(payload, field))
    {
        for (Candidate const& candidate : candidates)
            if (!candidate.name.empty() && candidate.name == field)
                return candidate.guid;

        return fallback;
    }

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
