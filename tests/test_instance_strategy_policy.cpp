#include "TestHarness.h"
#include "InstanceStrategyPolicy.h"

using namespace InstanceStrategyPolicy;

TEST(instance_strategy_is_due_when_the_bot_stands_on_another_map_than_the_strategy_was_chosen_for)
{
    CHECK(Due(true, 0, 960));          // the finder teleported it from the capital into the Jade Serpent
    CHECK(Due(true, NO_MAP, 0));       // never chosen
    CHECK(!Due(true, 960, 960));       // already applied: no work on the next ticks
    CHECK(Due(true, 960, 0));          // left the dungeon: the strategy is removed
}

TEST(instance_strategy_is_never_due_when_the_config_switch_is_off)
{
    CHECK(!Due(false, 0, 960));
    CHECK(!Due(false, NO_MAP, 960));
}

TEST(instance_strategy_is_due_again_when_the_difficulty_changes_on_the_same_map)
{
    CHECK(Due(true, 996, 996, 3, 4));      // Terrace of Endless Spring, normal then heroic
    CHECK(!Due(true, 996, 996, 3, 3));
    CHECK(!Due(false, 996, 996, 3, 4));
    CHECK(Due(true, 0, 960, 0, 0));        // the map alone is enough
}

TEST(instance_strategy_a_difficulty_change_does_not_reset_the_bot_but_a_map_change_does)
{
    CHECK(ResetsState(0, 960));
    CHECK(!ResetsState(996, 996));
    CHECK(MapChanged(NO_MAP, 0));
}
