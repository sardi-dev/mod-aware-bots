#include "TestHarness.h"
#include "DungeonRegroupPolicy.h"

TEST(dungeon_regroup_distance_and_scope)
{
    CHECK(!DungeonRegroupPolicy::Due(false, 40, false, false, false, false, true));
    CHECK(!DungeonRegroupPolicy::Due(true, 20, false, false, false, false, true));
    CHECK(DungeonRegroupPolicy::Due(true, 20.1f, false, false, false, false, true));
    CHECK(!DungeonRegroupPolicy::Due(true, 40, true, false, false, false, true));
}

TEST(dungeon_regroup_recovery_and_lost_sight)
{
    CHECK(!DungeonRegroupPolicy::Due(true, 30, false, true, true, false, true));
    CHECK(!DungeonRegroupPolicy::Due(true, 30, false, true, false, true, true));
    CHECK(DungeonRegroupPolicy::Due(true, 30, false, true, false, false, true));
    CHECK(DungeonRegroupPolicy::Due(true, 30, false, true, false, true, false));
    CHECK(DungeonRegroupPolicy::Due(true, 30, false, false, false, true, true));
}
