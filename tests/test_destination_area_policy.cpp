/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "DestinationAreaPolicy.h"

#include <cstdint>

using namespace DestinationArea;

TEST(destination_area_a_model_under_the_terrain_does_not_count_for_an_object_above_it)
{
    // object at 20 on terrain at 10, model ground at 5: the model is buried below the open ground
    CHECK(TerrainHidesModel(20.0f, 10.0f, 5.0f));
    // the model's floor is above the terrain (a building on the ground): the model counts
    CHECK(!TerrainHidesModel(20.0f, 10.0f, 12.0f));
    // the object is well below the terrain (a cave or a cellar): the model counts
    CHECK(!TerrainHidesModel(5.0f, 10.0f, 3.0f));
    // the allowance is 2 yards under the terrain: an object at 8.5 still counts as on it, one at 7.5 does not
    CHECK(TerrainHidesModel(8.5f, 10.0f, 5.0f));
    CHECK(!TerrainHidesModel(7.5f, 10.0f, 5.0f));
}

TEST(destination_area_a_missing_terrain_file_never_hides_a_model)
{
    // GridMap reports -100000 when its file is missing
    CHECK(!TerrainHidesModel(10.0f, -100000.0f, 5.0f));
}

TEST(destination_area_model_area_wins_even_with_a_zero_flag)
{
    CHECK(PickAreaFlag(true, 77, 12) == 77);
    CHECK(PickAreaFlag(true, 0, 12) == 0);
    CHECK(PickAreaFlag(false, 77, 12) == 12);
}

TEST(destination_area_check_plan_takes_the_first_spawns_and_one_model_zone_each)
{
    CheckPlan plan(2);
    CHECK(plan.Wants(0, false, 1));
    CHECK(plan.Wants(1, true, 10));
    // past the first two: plain terrain is skipped
    CHECK(!plan.Wants(2, false, 1));
    // zone 10 was already seen among the first two
    CHECK(!plan.Wants(3, true, 10));
    // a model zone not seen yet is taken once
    CHECK(plan.Wants(4, true, 11));
    CHECK(!plan.Wants(5, true, 11));
    // the same zone on another map is another key
    CHECK(plan.Wants(6, true, (uint64_t(1) << 32) | 11));
}

TEST(destination_area_check_plan_with_zero_first_spawns_checks_model_zones_only)
{
    CheckPlan plan(0);
    CHECK(!plan.Wants(0, false, 1));
    CHECK(plan.Wants(1, true, 2));
    CHECK(!plan.Wants(2, true, 2));
}

TEST(destination_area_tally_is_trusted_until_one_difference)
{
    Tally tally;
    CHECK(tally.Trusted());
    tally.Record(1, 100, 100);
    tally.Record(2, 200, 200);
    CHECK(tally.Compared() == 2);
    CHECK(tally.Mismatches() == 0);
    CHECK(tally.Trusted());

    tally.Record(3, 300, 301);
    CHECK(tally.Compared() == 3);
    CHECK(tally.Mismatches() == 1);
    CHECK(!tally.Trusted());
    CHECK(tally.First().size() == 1);
    CHECK(tally.First()[0].spawn == 3);
    CHECK(tally.First()[0].fullArea == 300);
    CHECK(tally.First()[0].quickArea == 301);
}

TEST(destination_area_tally_keeps_a_few_differences_and_counts_all)
{
    Tally tally;
    for (uint32_t i = 0; i < 40; ++i)
        tally.Record(i, 1, 2);
    CHECK(tally.Mismatches() == 40);
    CHECK(tally.First().size() == Tally::KEPT);
    CHECK(tally.First()[0].spawn == 0);
}
