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
