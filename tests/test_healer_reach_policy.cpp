#include "TestHarness.h"
#include "HealerReachPolicy.h"

TEST(healer_walks_to_the_tank_sooner_between_pulls)
{
    using namespace HealerReachPolicy;
    // Zul'Farrak: out of combat at 35.3 yd from the tank with a 38.5 yd heal distance.
    CHECK(Reach(false, 38.5f) == QUIET_REACH_YARDS);
    CHECK(35.3f > Reach(false, 38.5f));
    CHECK(Reach(true, 38.5f) == 38.5f);
    CHECK(Reach(false, 20.0f) == 20.0f);
}

TEST(healer_leaves_an_unreachable_tank_to_the_follow_between_pulls)
{
    using namespace HealerReachPolicy;
    // Shado-Pan build 79: out of combat, the tank on a piece of mesh she has no whole path to.
    CHECK(!WalksToTank(false, false));
    CHECK(WalksToTank(false, true));
    // In a fight she still walks as near as the mesh goes.
    CHECK(WalksToTank(true, false));
    CHECK(WalksToTank(true, true));
}
