#ifndef AWARE_BOTS_TANK_OFFHEAL_POLICY_H
#define AWARE_BOTS_TANK_OFFHEAL_POLICY_H

#include <cstdint>

// Slave Pens run of 2026-11-30: the protection paladin cast Flash of Light 11 times in the last fight, healing the healer
// and itself with 60 percent overheal, while the healer cast it on the same members. Flash of Light costs 37.8 percent of
// base mana, so the tank's pool (413 of 880) was gone after one cast and it ran its threat rotation on 81 mana. The shared
// paladin chain casts it at critical-heal rank for any member under the low health threshold, above the tank's taunt.
//
// With a healer alive and within reach the tank keeps its mana and its rotation and heals only a member about to die;
// with no healer to lean on (a group without one, or one out of sight or range) it heals from the low threshold as before.
namespace TankOffhealPolicy
{
constexpr bool MayHeal(bool healerInReach, std::uint32_t memberHealthPercent, std::uint32_t lowHealthPercent,
                       std::uint32_t criticalHealthPercent)
{
    return memberHealthPercent < (healerInReach ? criticalHealthPercent : lowHealthPercent);
}
}  // namespace TankOffhealPolicy

#endif
