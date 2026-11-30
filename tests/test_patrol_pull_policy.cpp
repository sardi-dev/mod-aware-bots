#include "TestHarness.h"
#include "PatrolPullPolicy.h"

namespace
{
using PatrolPullPolicy::NO_READING;
using PatrolPullPolicy::Patrol;

constexpr float AGGRO = 20.0f;

// Mennu on his ramp: 33 yd away at the first reading, 6 yd nearer 2 s later, walking toward the pull.
constexpr Patrol BossComing{ 33.0f, 39.0f, 2.0f, AGGRO, true, true };
}  // namespace

TEST(patrol_boss_coming_closer_holds)
{
    using namespace PatrolPullPolicy;
    CHECK(Threatens(BossComing));
    CHECK(Hold(BossComing, 0));
    // Outside the zone (20 + 20 yd) but projected inside it within the ten seconds ahead: 55 yd at 3 yd/s.
    CHECK(Hold(Patrol{ 55.0f, 61.0f, 2.0f, AGGRO, true, true }, 3));
    // The same speed 80 yd away does not reach the zone in time.
    CHECK(!Hold(Patrol{ 80.0f, 86.0f, 2.0f, AGGRO, true, true }, 0));
}

TEST(patrol_walking_away_pulls)
{
    using namespace PatrolPullPolicy;
    // Beyond the zone and going away.
    CHECK(!Hold(Patrol{ 60.0f, 54.0f, 2.0f, AGGRO, true, true }, 0));
    CHECK(!Hold(Patrol{ 45.0f, 40.0f, 2.0f, AGGRO, false, true }, 0));
    // Still inside the zone while walking away: the tank waits until it is beyond the margin.
    CHECK(Hold(Patrol{ 35.0f, 31.0f, 2.0f, AGGRO, true, true }, 0));
    CHECK(!Hold(Patrol{ 41.0f, 37.0f, 2.0f, AGGRO, true, true }, 0));
    // A creature that stopped beyond the zone does not close.
    CHECK(!Hold(Patrol{ 50.0f, 50.0f, 2.0f, AGGRO, false, true }, 0));
}

TEST(patrol_hold_ends_at_the_cap)
{
    using namespace PatrolPullPolicy;
    CHECK(Hold(BossComing, HOLD_CAP_SECONDS - 1));
    CHECK(!CapReached(HOLD_CAP_SECONDS - 1));
    CHECK(CapReached(HOLD_CAP_SECONDS));
    CHECK(!Hold(BossComing, HOLD_CAP_SECONDS));
    CHECK(!Hold(BossComing, HOLD_CAP_SECONDS + 60));
    CHECK(Threatens(BossComing));
}

TEST(patrol_idle_creature_does_not_count)
{
    using namespace PatrolPullPolicy;
    // Standing without a path, even inside the zone.
    CHECK(!Threatens(Patrol{ 15.0f, 15.0f, 2.0f, AGGRO, false, false }));
    CHECK(!Hold(Patrol{ 15.0f, NO_READING, 0.0f, AGGRO, true, false }, 0));
    // A pack member next to the mark is the pack; a boss never is.
    CHECK(PackMember(PACK_YARDS, false));
    CHECK(!PackMember(PACK_YARDS + 0.5f, false));
    CHECK(!PackMember(2.0f, true));
}

TEST(patrol_first_reading_and_margins)
{
    using namespace PatrolPullPolicy;
    CHECK_NEAR(ClosingSpeed(30.0f, 36.0f, 2.0f), 3.0f, 0.001f);
    CHECK_NEAR(ClosingSpeed(36.0f, 30.0f, 2.0f), -3.0f, 0.001f);
    CHECK_NEAR(ClosingSpeed(30.0f, NO_READING, 2.0f), 0.0f, 0.001f);
    CHECK_NEAR(ClosingSpeed(30.0f, 36.0f, 0.0f), 0.0f, 0.001f);
    // No earlier reading: a creature just outside the zone holds for one more reading, a far one does not.
    CHECK(Threatens(Patrol{ 40.0f, NO_READING, 0.0f, AGGRO, false, true }));
    CHECK(!Threatens(Patrol{ 70.0f, NO_READING, 0.0f, AGGRO, false, true }));
    // The margin: a plain creature inside radius + 10 holds, a boss inside radius + 20 holds.
    CHECK(Threatens(Patrol{ 30.0f, 30.0f, 2.0f, AGGRO, false, true }));
    CHECK(!Threatens(Patrol{ 31.0f, 31.0f, 2.0f, AGGRO, false, true }));
    CHECK(Threatens(Patrol{ 40.0f, 40.0f, 2.0f, AGGRO, true, true }));
    CHECK(!Threatens(Patrol{ 41.0f, 41.0f, 2.0f, AGGRO, true, true }));
}
