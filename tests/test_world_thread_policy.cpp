/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "WorldThreadPolicy.h"

namespace
{
constexpr int NONE = 0;
constexpr int WORLD = 1;
constexpr int MAP_A = 2;
}  // namespace

TEST(world_thread_runs_its_own_placement)
{
    CHECK(WorldThreadPolicy::RunsNow(WORLD, WORLD, NONE));
}

TEST(map_thread_hands_the_placement_over)
{
    CHECK(!WorldThreadPolicy::RunsNow(WORLD, MAP_A, NONE));
}

TEST(before_the_first_world_tick_the_caller_runs_the_placement)
{
    CHECK(WorldThreadPolicy::RunsNow(NONE, MAP_A, NONE));
    CHECK(WorldThreadPolicy::RunsNow(NONE, WORLD, NONE));
}

TEST(an_idle_placement_is_dropped_in_a_fight_or_an_instance_only)
{
    CHECK(!WorldThreadPolicy::DropsIdlePlacement(false, false, false));
    CHECK(WorldThreadPolicy::DropsIdlePlacement(false, true, false));
    CHECK(WorldThreadPolicy::DropsIdlePlacement(false, false, true));
}

TEST(a_revive_placement_is_never_dropped_by_the_idle_rule)
{
    CHECK(!WorldThreadPolicy::DropsIdlePlacement(true, true, true));
}

TEST(a_placement_the_full_queue_refused_is_asked_again_soon)
{
    CHECK(WorldThreadPolicy::QUEUE_FULL_RETRY_SECONDS > 0);
    CHECK(WorldThreadPolicy::QUEUE_FULL_RETRY_SECONDS < 600);
}
