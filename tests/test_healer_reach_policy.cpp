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
    // Shado-Pan build 79: out of combat, the tank on a pocket, the path ends 2.9 yd from him.
    CHECK(!WalksToTank(false, TankPath::PARTIAL, 2.9f));
    CHECK(!WalksToTank(false, TankPath::NONE, 0.0f));
    CHECK(WalksToTank(false, TankPath::WHOLE, 0.0f));
    // A partial path that ends far from him was cut by the polygon limit: still walked to.
    CHECK(WalksToTank(false, TankPath::PARTIAL, POCKET_EDGE_YARDS + 0.1f));
    // In a fight she still walks as near as the mesh goes.
    CHECK(WalksToTank(true, TankPath::PARTIAL, 2.9f));
    CHECK(WalksToTank(true, TankPath::NONE, 0.0f));
}
