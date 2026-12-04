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

// Ticket 210: the idle tick stood a bot up a moment after it sat down to eat, so the food ended and it ate again.
TEST(stand_sync_leaves_a_recovering_bot_seated)
{
    // A leader who stands: the sync stands an idle bot up, but not while it eats or drinks.
    CHECK(MirrorStand(true, false, true, false, true, true, false) == StandSync::Stand);
    CHECK(MirrorStand(true, false, true, false, true, true, true) == StandSync::Keep);
    // No leader: a seated bot stands up on an idle tick, unless it recovers.
    CHECK(MirrorStand(false, false, true, false, false, true, false) == StandSync::Stand);
    CHECK(MirrorStand(false, false, true, false, false, true, true) == StandSync::Keep);
    CHECK(MirrorStand(false, false, true, false, false, false, false) == StandSync::Keep);
    // A leader who sits: a close bot that is not moving sits with him.
    CHECK(MirrorStand(true, true, true, false, true, false, false) == StandSync::Sit);
    CHECK(MirrorStand(true, true, true, true, true, false, false) == StandSync::Keep);
    CHECK(MirrorStand(true, true, true, false, false, false, false) == StandSync::Keep);
    // A tick that waits for a cast or a walk changes nothing.
    CHECK(MirrorStand(true, false, false, false, true, true, false) == StandSync::Keep);
}

TEST(casts_wait_for_food_unless_they_answer_a_fight)
{
    Aim const self{};
    Aim const ally{ true, false, false, false };
    Aim const enemy{ true, true, false, false };
    Aim const fightingAlly{ true, false, true, false };
    Aim const deadAlly{ true, false, false, true };
    CHECK(CastAllowed(false, false, self));
    CHECK(!CastAllowed(true, false, self));
    CHECK(!CastAllowed(true, false, ally));
    CHECK(CastAllowed(true, false, enemy));
    CHECK(CastAllowed(true, false, fightingAlly));
    CHECK(CastAllowed(true, false, deadAlly));
    CHECK(!CastAllowed(true, false, Aim{ false, true, true, false }));
}

TEST(a_sit_cut_short_is_told_apart_from_a_full_one)
{
    Watch const food{ true, false, 20000 };
    CHECK(EndedEarly(food, false, 5000, false, false));
    CHECK(!EndedEarly(food, true, 5000, false, false));
    CHECK(!EndedEarly(food, false, 5000, true, false));
    CHECK(!EndedEarly(food, false, 19500, false, false));
    CHECK(!EndedEarly({}, false, 5000, false, false));
    Watch const drink{ false, true, 20000 };
    CHECK(EndedEarly(drink, false, 5000, true, false));
    CHECK(!EndedEarly(drink, false, 5000, false, true));
}

// Build 81 review: a ground cast at a pull went nowhere while the seated healer was not yet in combat itself.
// Build 82 review: Healing Rain sent through the unit cast (aimed at the bot) and a cast at x, y, z aimed at an enemy
// were judged by different rules; one rule now serves every path.
TEST(every_cast_path_follows_one_rule)
{
    Aim const self{};
    Aim const enemy{ true, true, false, false };
    // A group fight near the bot: a self-aimed ground spell goes ahead.
    CHECK(CastAllowed(true, true, self));
    // A solo bot with an enemy as its target: allowed the same way for the unit cast and the cast at x, y, z.
    CHECK(CastAllowed(true, false, enemy));
    CHECK(!CastAllowed(true, false, self));
    CHECK(REFUSED_CAST_BACKOFF_MS >= 1000);
}
