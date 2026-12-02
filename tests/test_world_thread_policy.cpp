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
