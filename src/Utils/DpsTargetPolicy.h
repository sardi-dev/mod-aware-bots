#ifndef DPS_TARGET_POLICY_H
#define DPS_TARGET_POLICY_H
#include <cstdint>
namespace DpsTargetPolicy
{
constexpr std::uint32_t StickinessMs = 3000;
constexpr unsigned SkullIcon = 7;
constexpr unsigned CrossIcon = 6;
enum Priority { HealerAttacker, MemberAttacker, Skull, Cross, TankTarget, Existing };
// BT-161: rescue threatened group members before following marks or the tank.
inline Priority Rank(bool healerVictim, bool otherNonTankVictim, bool skull, bool cross, bool tankTarget)
{
    if (healerVictim) return HealerAttacker;
    if (otherNonTankVictim) return MemberAttacker;
    if (skull) return Skull;
    if (cross) return Cross;
    if (tankTarget) return TankTarget;
    return Existing;
}

// BT-741: what the pick compares. The candidates came out of a std::set of pointers, so two units of the same rank were
// chosen by their memory address: a bot could swap between mobs of a pack from one tick to the next, and two bots
// picked differently. Within one rank the weakest dies first (a pack on the healer loses an attacker soonest), then the
// nearest (no walking), then the lower guid, so that the same group in the same fight picks the same mob every time.
struct Candidate
{
    Priority rank;
    std::uint64_t health;
    float distance;
    std::uint64_t guid;
};
inline bool PreferOver(Candidate const& a, Candidate const& b)
{
    if (a.rank != b.rank) return a.rank < b.rank;
    if (a.health != b.health) return a.health < b.health;
    if (a.distance != b.distance) return a.distance < b.distance;
    return a.guid < b.guid;
}
inline bool Keep(bool valid, std::uint32_t now, std::uint32_t since)
{ return valid && std::uint32_t(now - since) < StickinessMs; }

// Scarlet Halls 2026-11-27: the bots chose a pacified, leashed Angry Hound while five Watchmen hit the group. A pacified
// mob cannot attack, so it is the last choice while anything else attacks: 1 when the new unit wins on this alone, -1
// when the old one does, 0 when both or neither are pacified (the usual order decides).
constexpr int PacifiedOrder(bool newPacified, bool oldPacified)
{
    return newPacified == oldPacified ? 0 : (newPacified ? -1 : 1);
}
}
#endif
