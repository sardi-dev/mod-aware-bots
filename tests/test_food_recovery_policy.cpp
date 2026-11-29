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
