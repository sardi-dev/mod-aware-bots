#ifndef AWARE_BOTS_HEAL_OVERLAP_POLICY_H
#define AWARE_BOTS_HEAL_OVERLAP_POLICY_H

#include <cstdint>

// Slave Pens run of 2026-11-30: the healer and the protection paladin cast Flash of Light on the same member within the
// same second five times (08:58:29, 09:01:14, 09:01:33 and the tank's casts that followed), and the second heal landed on
// a full bar: 10056 of 10056, 8210 of 8210 healed for nothing. A Flash of Light costs 37.8 percent of base mana (332 of an
// 880 mana pool at level 60), so two casts on one member emptied a pool that three could not refill.
//
// The party heal target already skipped a member another healer was casting on, but only from the medium health threshold
// up (65 percent); under it every healer piled on the same member. One heal of this size covers the missing health of any
// member who is not about to die, so under the medium threshold the second healer takes the next member too. Under the
// critical threshold the member may be healed twice (the first heal may not arrive in time), and in a raid group the
// healers stay free to overlap as before (the raid's damage is spread over many targets and the heals are smaller).
namespace HealOverlapPolicy
{
// True when the member is a candidate for this healer's heal. `beingHealed` is true when another group member is casting a
// heal on him right now.
constexpr bool IsCandidate(bool raidGroup, std::uint32_t healthPercent, std::uint32_t criticalHealthPercent, bool beingHealed)
{
    return raidGroup || !beingHealed || healthPercent < criticalHealthPercent;
}

// A member at full health is never the heal target (his rank is 100 or more), so the group scan for casts in flight is
// not worth making for him.
constexpr bool NeedsOverlapCheck(bool raidGroup, std::uint32_t healthPercent)
{
    return !raidGroup && healthPercent < 100;
}
}  // namespace HealOverlapPolicy

#endif
