#include "TestHarness.h"
#include "WarriorGapCloserPolicy.h"

TEST(warrior_gap_closer_tank_and_target_rules)
{
    using WarriorGapCloserPolicy::Allowed;
    CHECK(Allowed(false, false, false, false, false, false, false, false));
    CHECK(Allowed(true, true, false, false, false, false, false, false));
    CHECK(!Allowed(true, false, false, false, false, false, false, false));
    CHECK(!Allowed(true, false, false, false, false, true, false, false));
    CHECK(!Allowed(true, false, true, false, false, false, false, false));
    CHECK(Allowed(true, false, true, false, false, true, false, false));
    CHECK(Allowed(true, false, false, true, true, false, false, false));
    CHECK(!Allowed(true, false, false, true, false, false, false, false));
    CHECK(Allowed(true, false, true, true, false, false, false, false));
    CHECK(!Allowed(true, false, false, false, false, true, true, false));
}

TEST(warrior_gap_closer_healer_intervene)
{
    using WarriorGapCloserPolicy::Allowed;
    CHECK(Allowed(true, false, false, false, false, false, true, true));
    CHECK(!Allowed(true, false, true, true, true, true, false, true));
    CHECK(Allowed(false, false, false, false, false, false, false, true));
    CHECK(Allowed(true, true, false, false, false, false, false, true));
}
