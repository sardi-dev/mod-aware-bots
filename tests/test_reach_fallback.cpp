#include "TestHarness.h"
#include "ReachFallbackPolicy.h"

#include <cmath>
#include <vector>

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
namespace
{
struct V { float x, y, z; };
// A straight path along x toward a target at x = 100, points every 4 yards from x = 60.
std::vector<V> StraightPath()
{
    std::vector<V> points;
    for (int i = 0; i <= 10; ++i)
        points.push_back({60.0f + 4.0f * i, 0.0f, 0.0f});
    return points;
}
V const TARGET{100.0f, 0.0f, 0.0f};
}

TEST(reach_fallback_cuts_the_last_segment_at_the_wanted_distance)
{
    // 21 yd wanted: x = 79 exactly, between the points at 76 (24 yd) and 80 (20 yd), not at 80 (4 yd closer than asked at most).
    std::vector<V> const path = StraightPath();
    Cut const cut = EndOfWalk(path.data(), path.size(), TARGET, 21.0f);
    CHECK(cut.keep == 5);
    CHECK(std::fabs(cut.x - 79.0f) < 0.01f);
    CHECK(std::fabs(DistanceBetween(V{cut.x, cut.y, cut.z}, TARGET) - 21.0f) < 0.01f);
}
TEST(reach_fallback_a_point_on_the_band_edge_ends_the_walk_there)
{
    std::vector<V> const path = StraightPath();
    Cut const cut = EndOfWalk(path.data(), path.size(), TARGET, 20.0f);
    CHECK(std::fabs(cut.x - 80.0f) < 0.01f);
}
TEST(reach_fallback_walks_to_the_last_point_when_none_is_inside_the_band)
{
    std::vector<V> path = StraightPath();
    path.resize(4);  // ends at x = 72, 28 yd from the target
    Cut const cut = EndOfWalk(path.data(), path.size(), TARGET, 20.0f);
    CHECK(cut.keep == 3);
    CHECK(std::fabs(cut.x - 72.0f) < 0.01f);
}
TEST(reach_fallback_a_bot_inside_the_band_walks_to_the_next_point)
{
    std::vector<V> const path = StraightPath();
    std::vector<V> const near(path.begin() + 6, path.end());  // starts at x = 84, 16 yd away
    Cut const cut = EndOfWalk(near.data(), near.size(), TARGET, 20.0f);
    CHECK(cut.keep == 1);
    CHECK(std::fabs(cut.x - 88.0f) < 0.01f);
}
TEST(reach_fallback_has_no_end_for_a_path_without_a_second_point)
{
    V const one[] = {{10.0f, 0.0f, 0.0f}};
    CHECK(EndOfWalk(one, 1, TARGET, 5.0f).keep == 0);
    CHECK(EndOfWalk(one, 0, TARGET, 5.0f).keep == 0);
    CHECK(EndOfWalk<V>(nullptr, 3, TARGET, 5.0f).keep == 0);
}
TEST(reach_fallback_starts_when_nothing_ran_before)
{
    Guard guard;
    CHECK(Decide(guard, 1000, 7, 37.7f, false) == Decision::START);
}
TEST(reach_fallback_leaves_a_walk_under_way_alone_for_five_seconds)
{
    Guard guard;
    Started(guard, 1000, 7, 37.7f);
    CHECK(Decide(guard, 3000, 7, 36.0f, true) == Decision::WAIT);
    CHECK(Decide(guard, 5999, 7, 36.0f, true) == Decision::WAIT);
}
TEST(reach_fallback_goes_again_after_a_walk_that_brought_the_bot_closer)
{
    Guard guard;
    Started(guard, 1000, 7, 37.7f);
    CHECK(Decide(guard, 4000, 7, 30.0f, false) == Decision::START);
    CHECK(!guard.blocked);
}
TEST(reach_fallback_stops_for_twenty_seconds_after_a_walk_that_did_not_help)
{
    Guard guard;
    Started(guard, 1000, 7, 37.7f);
    CHECK(Decide(guard, 6000, 7, 36.5f, true) == Decision::BLOCKED);
    CHECK(Decide(guard, 6000 + BLOCK_MS - 1, 7, 36.5f, false) == Decision::BLOCKED);
    CHECK(Decide(guard, 6000 + BLOCK_MS, 7, 36.5f, false) == Decision::START);
}
TEST(reach_fallback_a_stopped_walk_without_progress_blocks_at_once)
{
    Guard guard;
    Started(guard, 1000, 7, 37.7f);
    CHECK(Decide(guard, 2000, 7, 37.0f, false) == Decision::BLOCKED);
}
TEST(reach_fallback_guard_survives_the_clock_wrap)
{
    Guard guard;
    Started(guard, 0xFFFFFF00u, 7, 40.0f);
    CHECK(Decide(guard, 0x00000100u, 7, 40.0f, true) == Decision::WAIT);
    CHECK(Decide(guard, 0x00001500u, 7, 40.0f, false) == Decision::BLOCKED);  // 5.6 s on, no progress
    Guard old;
    Started(old, 0xFFFFFF00u, 7, 40.0f);
    CHECK(Decide(old, 0x00003000u, 7, 40.0f, false) == Decision::START);  // older than two windows: fresh
}
TEST(reach_fallback_a_walk_of_another_target_says_nothing_about_this_one)
{
    // Utgarde: a walk began 37.7 yd from one mark; the next pull is a mark 49 yd away.
    Guard guard;
    Started(guard, 1000, 7, 37.7f);
    CHECK(Decide(guard, 3000, 8, 49.0f, true) == Decision::START);
    CHECK(!guard.active);
    CHECK(!guard.blocked);
}
TEST(reach_fallback_an_old_walk_of_the_same_target_starts_fresh)
{
    Guard guard;
    Started(guard, 1000, 7, 37.7f);
    CHECK(Decide(guard, 1000 + 2 * PROGRESS_WINDOW_MS, 7, 49.0f, false) == Decision::START);
    CHECK(!guard.blocked);
}
TEST(reach_fallback_a_block_holds_for_its_own_target_only)
{
    Guard guard;
    Started(guard, 1000, 7, 37.7f);
    CHECK(Decide(guard, 2000, 7, 37.0f, false) == Decision::BLOCKED);
    CHECK(Decide(guard, 3000, 8, 40.0f, false) == Decision::START);
}
TEST(reach_fallback_a_refused_path_is_not_asked_again_for_twenty_seconds)
{
    Guard guard;
    Refused(guard, 1000, 7);
    CHECK(Decide(guard, 1000 + BLOCK_MS - 1, 7, 40.0f, false) == Decision::BLOCKED);
    CHECK(Decide(guard, 1000 + BLOCK_MS, 7, 40.0f, false) == Decision::START);
}
TEST(reach_fallback_logs_once_per_target_and_window)
{
    CHECK(LogDue(false, 5000, 5001));
    CHECK(LogDue(true, 0, 5001));
    CHECK(!LogDue(true, 5000, 5000 + LOG_MS - 1));
    CHECK(LogDue(true, 5000, 5000 + LOG_MS));
}
