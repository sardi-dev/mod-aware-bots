#include "TestHarness.h"
#include "PullStandPolicy.h"

using namespace PullStandPolicy;

TEST(pull_stand_distance_is_melee_reach_out_of_sight)
{
    CHECK(StandDistance(true, 27.0f, 5.0f) == 27.0f);
    CHECK(StandDistance(false, 27.0f, 5.0f) == 5.0f);
    CHECK(StandDistance(false, 3.0f, 5.0f) == 3.0f);
    CHECK(StandDistance(true, 0.0f, 5.0f) == MIN_STAND_YARDS);
}
TEST(pull_stand_point_lies_on_the_line_from_the_mark_to_the_tank)
{
    Point const p = StandPoint({ 134.0f, -413.0f }, { 165.0f, -418.0f }, 5.0f);
    float const dx = p.x - 165.0f;
    float const dy = p.y + 418.0f;
    CHECK(std::fabs(std::sqrt(dx * dx + dy * dy) - 5.0f) < 0.01f);
    CHECK(p.x < 165.0f && p.x > 159.0f);
}
TEST(pull_stand_point_does_not_walk_back)
{
    Point const p = StandPoint({ 150.0f, -415.0f }, { 160.0f, -415.0f }, 27.0f);
    CHECK(p.x == 150.0f && p.y == -415.0f);
}
TEST(pull_stand_pack_members_come_with_the_mark)
{
    CHECK(PackOfMark(8.0f, false));
    CHECK(!PackOfMark(8.0f, true));
    CHECK(!PackOfMark(20.0f, false));
}
TEST(pull_stand_wakes_a_creature_inside_its_aggro_in_sight)
{
    // Underbog pull 22: Myrmidons and Warriors 20 and 21 yd from the mark, aggro 23 or so, the tank walks to melee.
    CHECK(WakesAtStand(15.0f, 23.0f, true, 20.0f, false));
    CHECK(WakesAtStand(26.0f, 23.0f, true, 20.0f, false));
    CHECK(!WakesAtStand(26.5f, 23.0f, true, 20.0f, false));
}
TEST(pull_stand_ignores_what_cannot_see_the_stand_and_the_pack)
{
    // the Oracles 24 yd higher behind a wall do not see it
    CHECK(!WakesAtStand(10.0f, 23.0f, false, 20.0f, false));
    CHECK(!WakesAtStand(10.0f, 23.0f, true, 8.0f, false));
    CHECK(WakesAtStand(10.0f, 23.0f, true, 8.0f, true));
}
TEST(pull_stand_goes_when_nobody_wakes)
{
    CHECK(Decide(0, false, 0) == Step::Go);
    CHECK(Decide(0, true, 0) == Step::Go);
}
TEST(pull_stand_prefers_a_quiet_spot_over_waiting)
{
    CHECK(Decide(3, true, 0) == Step::QuietSpot);
    CHECK(Decide(3, true, HOLD_CAP_SECONDS) == Step::QuietSpot);
}
TEST(pull_stand_holds_then_pulls_after_the_cap)
{
    CHECK(Decide(3, false, 0) == Step::Hold);
    CHECK(Decide(3, false, HOLD_CAP_SECONDS - 1) == Step::Hold);
    CHECK(Decide(3, false, HOLD_CAP_SECONDS) == Step::Go);
}
