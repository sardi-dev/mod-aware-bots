/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "RunInPlacePolicy.h"

using namespace RunInPlacePolicy;

TEST(run_in_place_four_launches_without_progress_are_found)
{
    Watch w;
    Kind found = Kind::None;
    // A new movement every second, never more than a yard from the start: the fourth launch is found.
    for (uint32_t t = 0; t < 4; ++t)
    {
        Kind const k = Observe(w, 0.5f * (t % 2), 0.0f, 0.0f, true, false, 100 + t, 1000 + t * 1000);
        if (k != Kind::None)
            found = k;
        if (t < 3)
            CHECK(k == Kind::None);
    }
    CHECK(found == Kind::Restarts);
}

TEST(run_in_place_short_stops_between_launches_keep_the_count)
{
    Watch w;
    Kind found = Kind::None;
    for (uint32_t t = 0; t < 4; ++t)
    {
        uint32_t const base = 1000 + t * 1200;
        found = Observe(w, 0.3f, 0.0f, 0.0f, true, false, 200 + t, base);
        if (found != Kind::None)
            break;
        // the short move ends: flags off, spline done, for 500 ms
        CHECK(Observe(w, 0.3f, 0.0f, 0.0f, false, true, 200 + t, base + 500) == Kind::None);
    }
    CHECK(found == Kind::Restarts);
}

TEST(run_in_place_a_long_stop_ends_the_watch)
{
    Watch w;
    CHECK(Observe(w, 0.0f, 0.0f, 0.0f, true, false, 1, 1000) == Kind::None);
    CHECK(Observe(w, 0.0f, 0.0f, 0.0f, false, true, 1, 1500) == Kind::None);
    CHECK(Observe(w, 0.0f, 0.0f, 0.0f, false, true, 1, 3600) == Kind::None);
    CHECK(w.sinceMs == 0u);
}

TEST(run_in_place_a_real_walk_is_not_found)
{
    Watch w;
    for (uint32_t t = 0; t <= 10; ++t)
        CHECK(Observe(w, 3.0f * t, 0.0f, 0.0f, true, false, 100 + t, 1000 + t * 1000) == Kind::None);
}

TEST(run_in_place_one_long_movement_in_place_is_not_restarts)
{
    Watch w;
    for (uint32_t t = 0; t <= 10; ++t)
        CHECK(Observe(w, 0.0f, 0.0f, 0.0f, true, false, 7, 1000 + t * 1000) == Kind::None);
}

TEST(run_in_place_slow_launches_outside_the_window_are_not_found)
{
    Watch w;
    // one launch every 2.5 s: never four within 6 s
    for (uint32_t t = 0; t <= 8; ++t)
        CHECK(Observe(w, 0.5f, 0.0f, 0.0f, true, false, 300 + t, 1000 + t * 2500) == Kind::None);
}

TEST(run_in_place_leftover_flags_are_found_after_three_seconds)
{
    Watch w;
    CHECK(Observe(w, 1.0f, 1.0f, 0.0f, true, true, 9, 1000) == Kind::None);
    CHECK(Observe(w, 1.0f, 1.0f, 0.0f, true, true, 9, 2500) == Kind::None);
    CHECK(Observe(w, 1.0f, 1.0f, 0.0f, true, true, 9, 3999) == Kind::None);
    CHECK(Observe(w, 1.0f, 1.0f, 0.0f, true, true, 9, 4000) == Kind::Leftover);
}
