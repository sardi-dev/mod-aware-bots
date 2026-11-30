#include "TestHarness.h"
#include "FoodRecoveryPolicy.h"

using namespace FoodRecoveryPolicy;

TEST(food_recovery_skips_only_the_active_kind_and_existing_buff)
{
    CHECK(UseFood({}));
    CHECK(UseDrink({}));
    CHECK(!UseFood({ true, false }));
    CHECK(UseDrink({ true, false }));
    CHECK(!UseDrink({ true, false }, true));
    CHECK(UseFood({ false, true }));
    CHECK(!UseDrink({ false, true }));
    CHECK(!UseFood({ true, true }));
    CHECK(!UseDrink({ true, true }));
    CHECK(!UseFood({}, true));
    CHECK(!UseDrink({}, true, true));
}

TEST(food_recovery_holds_until_full_or_interrupted)
{
    CHECK(HoldPosition({ true, false }, false, true, false, false));
    CHECK(HoldPosition({ false, true }, true, false, false, false));
    CHECK(HoldPosition({ true, true }, true, false, false, false));
    CHECK(!HoldPosition({ true, true }, true, true, false, false));
    CHECK(!HoldPosition({}, false, false, false, false));
    CHECK(!HoldPosition({ true, true }, false, false, true, false));
    CHECK(!HoldPosition({ true, true }, false, false, false, true));
}

TEST(dungeon_drink_thresholds_follow_role_and_dungeon)
{
    CHECK(DungeonDrinkThreshold(true, true, 50, 70) == 70);
    CHECK(DungeonDrinkThreshold(true, false, 50, 70) == 50);
    CHECK(DungeonDrinkThreshold(false, true, 50, 70) == 50);
    CHECK(DungeonDrinkThreshold(true, true, 50, 80) == 80);
    CHECK(DungeonDrinkDue(69.99f, true, false, 70));
    CHECK(!DungeonDrinkDue(70.0f, true, false, 70));
    CHECK(DungeonDrinkDue(49.99f, false, true, 50));
    CHECK(!DungeonDrinkDue(50.0f, false, true, 50));
    CHECK(!DungeonDrinkDue(10.0f, false, false, 70));
    CHECK(!DungeonDrinkDue(0.0f, true, false, 0));
}
