/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#include "TestHarness.h"
#include "BugSquadZonePolicy.h"

using namespace BugSquadZonePolicy;

TEST(BugSquadZoneSelection)
{
    std::vector<Zone> zones = {{1, 0, 5, 10}, {2, 0, 10, 20}, {3, 0, 10, 15},
                               {4, 0, 21, 30}, {5, 1, 10, 20}};
    CHECK(!Choose(zones, 0, {}, {}));
    CHECK(Choose(zones, 0, {12, 10}, {})->id == 2);
    CHECK(Choose(zones, 0, {12, 10}, {2})->id == 3);
    CHECK(Choose(zones, 1, {12}, {})->id == 5);
    CHECK(Choose(zones, 0, {25}, {})->id == 4);
    CHECK(Choose(zones, 0, {10}, {2}, zones[1])->id == 3);
    CHECK(!Choose(zones, 0, {10}, {2, 3}, zones[2]));
    CHECK(Choose(zones, 0, {21}, {2, 3}, zones[2])->id == 4);
}

TEST(BugSquadZoneCompletion)
{
    CHECK(!Done(59, 60, 120, true, false));
    CHECK(Done(60, 60, 120, true, false));
    CHECK(!Done(119, 60, 120, true, true));
    CHECK(!Done(119, 60, 120, false, false));
    CHECK(Done(120, 60, 120, false, false));
    CHECK(!Done(1000, 60, 0, false, false));
}
