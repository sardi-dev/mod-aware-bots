/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "PlacementDangerPolicy.h"
#include "TestHarness.h"

TEST(placement_danger_level_bands_and_special_creatures)
{
    using namespace PlacementDanger;
    CHECK(!Unsafe({}, 57));
    CHECK(!Unsafe({68, false, false}, 57));
    CHECK(Unsafe({69, false, false}, 57));
    CHECK(!Unsafe({69, false, false}, 60));
    CHECK(Unsafe({1, true, false}, 90));
    CHECK(!Unsafe({1, false, true, 1}, 90));     // elites far below the bot are no danger
    CHECK(Unsafe({55, false, true, 55}, 57));    // an elite within the margin is
    CHECK(Unsafe({60, false, true, 60}, 57));
    CHECK(!Unsafe({53, false, true, 53}, 57));
    CHECK(!Unsafe({60, false, true, 30}, 57));   // a level 30 elite beside a level 60 normal mob
}

TEST(placement_danger_aggregates_facts)
{
    using namespace PlacementDanger;
    Facts facts;
    Add(facts, 90, false, false);
    Add(facts, 10, true, false);
    Add(facts, 20, false, true);
    CHECK(facts.maxLevel == 90);
    CHECK(facts.guardOrService);
    CHECK(facts.elite);
    CHECK(facts.maxEliteLevel == 20);
}

TEST(placement_danger_cell_boundaries_and_neighbours)
{
    using namespace PlacementDanger;
    CHECK(Key(1, -0.01f, -40.0f) == (Cell{1, -1, -1}));
    CHECK(Key(1, 40.0f, 0.0f) == (Cell{1, 1, 0}));
    Cells cells;
    Add(cells[Key(0, 40.0f, 40.0f)], 90, true, false);
    CHECK(UnsafeNearby(cells, 0, 0.0f, 0.0f, 57));
    CHECK(!UnsafeNearby(cells, 1, 0.0f, 0.0f, 57));
    CHECK(!UnsafeNearby(cells, 0, -40.0f, 0.0f, 57));
    cells.clear();
    Add(cells[Key(0, -40.0f, -40.0f)], 90, true, false);
    CHECK(UnsafeNearby(cells, 0, 0.0f, 0.0f, 57));
}
