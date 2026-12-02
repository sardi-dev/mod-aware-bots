#include "TestHarness.h"
#include "ReachFallbackPolicy.h"

using namespace ReachFallbackPolicy;

TEST(reach_fallback_needs_a_complete_open_dry_path_without_doors)
{
    CHECK(PathAllowed(0x01, true, false, false));
    CHECK(!PathAllowed(0x01 | 0x04, true, false, false));   // incomplete
    CHECK(!PathAllowed(0x01 | 0x10, true, false, false));   // a shortcut with no mesh
    CHECK(!PathAllowed(0x02, true, false, false));
    CHECK(!PathAllowed(0x01, false, false, false));         // a gate said no
    CHECK(!PathAllowed(0x01, true, true, false));           // water on the way
    CHECK(!PathAllowed(0x01, true, false, true));           // a closed door
}
TEST(reach_fallback_ends_at_the_first_point_inside_the_wanted_distance)
{
    float const d[] = {37.7f, 33.0f, 29.0f, 25.0f, 21.0f, 17.0f, 13.0f};
    CHECK(EndIndex(d, 7, 20.8f) == 5);
    CHECK(EndIndex(d, 7, 40.0f) == 1);
    CHECK(EndIndex(d, 7, 5.0f) == 6);
}
TEST(reach_fallback_has_no_end_for_a_path_without_a_second_point)
{
    float const d[] = {10.0f};
    CHECK(EndIndex(d, 1, 5.0f) == -1);
    CHECK(EndIndex(d, 0, 5.0f) == -1);
    CHECK(EndIndex(nullptr, 3, 5.0f) == -1);
}
TEST(reach_fallback_starts_when_nothing_ran_before)
{
    Guard guard;
    CHECK(Decide(guard, 1000, 37.7f, false) == Decision::START);
}
TEST(reach_fallback_leaves_a_walk_under_way_alone_for_five_seconds)
{
    Guard guard;
    Started(guard, 1000, 37.7f);
    CHECK(Decide(guard, 3000, 36.0f, true) == Decision::WAIT);
    CHECK(Decide(guard, 5999, 36.0f, true) == Decision::WAIT);
}
TEST(reach_fallback_goes_again_after_a_walk_that_brought_the_bot_closer)
{
    Guard guard;
    Started(guard, 1000, 37.7f);
    CHECK(Decide(guard, 4000, 30.0f, false) == Decision::START);
    CHECK(!guard.blocked);
}
TEST(reach_fallback_stops_for_twenty_seconds_after_a_walk_that_did_not_help)
{
    Guard guard;
    Started(guard, 1000, 37.7f);
    CHECK(Decide(guard, 6000, 36.5f, true) == Decision::BLOCKED);
    CHECK(Decide(guard, 6000 + BLOCK_MS - 1, 36.5f, false) == Decision::BLOCKED);
    CHECK(Decide(guard, 6000 + BLOCK_MS, 36.5f, false) == Decision::START);
}
TEST(reach_fallback_a_stopped_walk_without_progress_blocks_at_once)
{
    Guard guard;
    Started(guard, 1000, 37.7f);
    CHECK(Decide(guard, 2000, 37.0f, false) == Decision::BLOCKED);
}
TEST(reach_fallback_guard_survives_the_clock_wrap)
{
    Guard guard;
    Started(guard, 0xFFFFFF00u, 40.0f);
    CHECK(Decide(guard, 0x00000100u, 40.0f, true) == Decision::WAIT);
    CHECK(Decide(guard, 0x00001500u, 40.0f, false) == Decision::BLOCKED);
}
TEST(reach_fallback_logs_once_per_target_and_window)
{
    CHECK(LogDue(false, 5000, 5001));
    CHECK(LogDue(true, 0, 5001));
    CHECK(!LogDue(true, 5000, 5000 + LOG_MS - 1));
    CHECK(LogDue(true, 5000, 5000 + LOG_MS));
}
