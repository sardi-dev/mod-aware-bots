#ifndef AWARE_BOTS_BUFF_RECAST_POLICY_H
#define AWARE_BOTS_BUFF_RECAST_POLICY_H

#include <algorithm>
#include <cstdint>
#include <ctime>

// BT-176: the Deadmines run of 2026-11-13 shows the protection paladin casting Blessing of Might (19740) 212 times in 34
// minutes, one cast every 4.3 s, the paladin's own party buff check, with mana going from 95 to 100 percent between the
// casts. Whatever keeps the buff from being found on its target, the same blessing on the same member is not cast again
// before this many seconds.
//
// Slave Pens run of 2026-11-30: the two paladins still tried Blessing of Might on the leader every 30 s for the whole run
// (17 and 16 times) and the aura never appeared there. A blessing costs 5 percent of base mana, and at level 60 the whole
// pool is 880 mana, so each wasted cast is 44 mana for the healer. The wait therefore doubles with every cast that did not
// bring the aura, up to a ceiling, and a blessing is not started while the caster is low on mana.
namespace BuffRecastPolicy
{
constexpr time_t BLESSING_RECAST_SECONDS = 30;
// The wait stops growing here: the aura may be missing for a reason that ends (the member comes into range), so the cast is
// still tried now and then.
constexpr time_t BLESSING_RECAST_CEILING_SECONDS = 600;
// A blessing is a convenience, a heal is not: below this mana percentage the paladin keeps its mana (the dungeon drink
// threshold is 50, so a healer that is about to sit down does not spend a cast first).
constexpr std::uint32_t BLESSING_MIN_MANA_PERCENT = 60;

// The wait after `missedCasts` casts on the same member that did not bring the aura: 30, 60, 120, 240, 480, 600 seconds.
constexpr time_t RecastDelaySeconds(std::uint32_t missedCasts)
{
    time_t delay = BLESSING_RECAST_SECONDS;
    for (std::uint32_t i = 0; i < missedCasts && delay < BLESSING_RECAST_CEILING_SECONDS; ++i)
        delay *= 2;
    return std::min(delay, BLESSING_RECAST_CEILING_SECONDS);
}

// `missedCasts` counts the casts on this same member since the aura was last seen on him (0 for the first cast).
constexpr bool RecastAllowed(bool sameTargetAsLast, time_t secondsSinceLast, std::uint32_t missedCasts = 0)
{
    return !sameTargetAsLast || secondsSinceLast >= RecastDelaySeconds(missedCasts);
}

// The count after a cast that goes out now. A cast on another member starts over, and so does one that follows a gap as long
// as the ceiling: the aura of a blessing lasts an hour, so a recast that late is an ordinary refresh, not a retry.
constexpr std::uint32_t MissedCastsAfterCast(bool sameTargetAsLast, time_t secondsSinceLast, std::uint32_t missedCasts)
{
    return sameTargetAsLast && secondsSinceLast < BLESSING_RECAST_CEILING_SECONDS ? missedCasts + 1 : 0;
}

constexpr bool ManaAllowsBlessing(std::uint32_t manaPercent) { return manaPercent >= BLESSING_MIN_MANA_PERCENT; }
}

#endif
