#include "TestHarness.h"
#include "MoveFarTrace.h"
#include "QuestGiverDetourPolicy.h"
#include "RouteWalkPolicy.h"
#include "StaleMovePolicy.h"

// BT-790 quest-giver detour -----------------------------------------------------------------------------------------

TEST(detour_gives_up_a_giver_after_three_empty_visits)
{
    QuestGiverDetourPolicy::State state;
    uint64_t const giver = 0x1234;
    uint32_t now = 1000;
    CHECK(!QuestGiverDetourPolicy::OnVisit(state, giver, now, false));
    CHECK(!QuestGiverDetourPolicy::OnVisit(state, giver, now += 5000, false));
    CHECK(QuestGiverDetourPolicy::OnVisit(state, giver, now += 5000, false));
    CHECK(QuestGiverDetourPolicy::IsBlocked(state, giver, now + 1000));
}

TEST(detour_visit_with_a_result_clears_the_count)
{
    QuestGiverDetourPolicy::State state;
    uint64_t const giver = 7;
    CHECK(!QuestGiverDetourPolicy::OnVisit(state, giver, 1000, false));
    CHECK(!QuestGiverDetourPolicy::OnVisit(state, giver, 6000, false));
    CHECK(!QuestGiverDetourPolicy::OnVisit(state, giver, 11000, true));
    CHECK(!QuestGiverDetourPolicy::OnVisit(state, giver, 16000, false));
    CHECK(!QuestGiverDetourPolicy::OnVisit(state, giver, 21000, false));
    CHECK(!QuestGiverDetourPolicy::IsBlocked(state, giver, 22000));
}

TEST(detour_gives_up_a_walk_that_does_not_arrive)
{
    QuestGiverDetourPolicy::State state;
    uint64_t const giver = 99;
    uint32_t const start = 10000;
    bool blocked = false;
    uint32_t now = start;
    // A pick every 5 s, as the detour's own wait makes them.
    while (!blocked && now < start + 10 * QuestGiverDetourPolicy::MAX_WALK_MS)
    {
        blocked = QuestGiverDetourPolicy::OnPick(state, giver, now);
        if (!blocked)
            now += 5000;
    }
    CHECK(blocked);
    CHECK(now - start >= QuestGiverDetourPolicy::MAX_WALK_MS);
    CHECK(now - start < QuestGiverDetourPolicy::MAX_WALK_MS + 5000);
    CHECK(QuestGiverDetourPolicy::IsBlocked(state, giver, now + 1));
}

TEST(detour_block_ends_and_other_givers_are_free)
{
    QuestGiverDetourPolicy::State state;
    uint32_t const now = 5000;
    QuestGiverDetourPolicy::Block(state, 1, now);
    CHECK(QuestGiverDetourPolicy::IsBlocked(state, 1, now + QuestGiverDetourPolicy::BLOCK_MS - 1));
    CHECK(!QuestGiverDetourPolicy::IsBlocked(state, 1, now + QuestGiverDetourPolicy::BLOCK_MS));
    CHECK(!QuestGiverDetourPolicy::IsBlocked(state, 2, now + 1));
}

TEST(detour_trip_budget_stops_other_givers_but_not_the_ender)
{
    using QuestGiverDetourPolicy::TripAllowsDetour;
    uint32_t const cap = QuestGiverDetourPolicy::MAX_TRIP_DETOUR_TICKS;
    CHECK(TripAllowsDetour(false, cap * 10, false));   // no trip: the detour has no budget
    CHECK(TripAllowsDetour(true, 0, false));
    CHECK(TripAllowsDetour(true, cap - 1, false));
    CHECK(!TripAllowsDetour(true, cap, false));
    CHECK(!TripAllowsDetour(true, cap * 3, false));
    CHECK(TripAllowsDetour(true, cap * 3, true));      // the trip's own ender stays allowed
}

TEST(detour_block_survives_the_clock_wrap)
{
    QuestGiverDetourPolicy::State state;
    uint32_t const now = 0xFFFFFFFFu - 1000;
    QuestGiverDetourPolicy::Block(state, 5, now);
    CHECK(QuestGiverDetourPolicy::IsBlocked(state, 5, now + 2000));
    CHECK(!QuestGiverDetourPolicy::IsBlocked(state, 5, now + QuestGiverDetourPolicy::BLOCK_MS + 5));
}

TEST(detour_new_giver_resets_the_walk_clock)
{
    QuestGiverDetourPolicy::State state;
    uint32_t now = 1000;
    for (int i = 0; i < 10; ++i)
        CHECK(!QuestGiverDetourPolicy::OnPick(state, 1, now += 5000));
    // Another giver starts its own clock.
    CHECK(!QuestGiverDetourPolicy::OnPick(state, 2, now += 5000));
    CHECK(!QuestGiverDetourPolicy::OnPick(state, 2, now += 5000));
}

TEST(detour_a_late_pick_of_the_same_giver_starts_a_new_walk)
{
    QuestGiverDetourPolicy::State state;
    CHECK(!QuestGiverDetourPolicy::OnPick(state, 3, 1000));
    // An hour later (quest clock): not the same walk.
    CHECK(!QuestGiverDetourPolicy::OnPick(state, 3, 1000 + 3600 * 1000));
    CHECK(!QuestGiverDetourPolicy::IsBlocked(state, 3, 1000 + 3600 * 1000));
}

TEST(detour_keeps_only_the_newest_blocks)
{
    QuestGiverDetourPolicy::State state;
    for (uint64_t key = 1; key <= QuestGiverDetourPolicy::MAX_BLOCKED + 1; ++key)
        QuestGiverDetourPolicy::Block(state, key, 1000);
    CHECK(!QuestGiverDetourPolicy::IsBlocked(state, 1, 2000));
    CHECK(QuestGiverDetourPolicy::IsBlocked(state, QuestGiverDetourPolicy::MAX_BLOCKED + 1, 2000));
}

// BT-790 stale movement flags -------------------------------------------------------------------------------------

TEST(stale_move_a_bot_that_walks_is_never_stale)
{
    StaleMovePolicy::Watch watch;
    uint32_t now = 1000;
    for (int i = 0; i < 20; ++i)
        CHECK(!StaleMovePolicy::Stale(watch, float(i) * 5.0f, 0.0f, 10.0f, now += 2000));
}

TEST(stale_move_a_flag_without_movement_goes_stale)
{
    StaleMovePolicy::Watch watch;
    CHECK(!StaleMovePolicy::Stale(watch, 10.0f, 10.0f, 5.0f, 1000));
    CHECK(!StaleMovePolicy::Stale(watch, 10.5f, 10.0f, 5.0f, 1000 + StaleMovePolicy::STALE_MS - 1));
    CHECK(StaleMovePolicy::Stale(watch, 10.5f, 10.2f, 5.0f, 1000 + StaleMovePolicy::STALE_MS));
    // The watch starts over after the answer.
    CHECK(!StaleMovePolicy::Stale(watch, 10.5f, 10.2f, 5.0f, 1000 + StaleMovePolicy::STALE_MS + 1));
}

TEST(stale_move_a_stop_resets_the_watch)
{
    StaleMovePolicy::Watch watch;
    CHECK(!StaleMovePolicy::Stale(watch, 1.0f, 1.0f, 1.0f, 1000));
    StaleMovePolicy::NotMoving(watch);
    CHECK(!StaleMovePolicy::Stale(watch, 1.0f, 1.0f, 1.0f, 1000 + 2 * StaleMovePolicy::STALE_MS));
}

TEST(stale_move_height_change_counts_as_movement)
{
    StaleMovePolicy::Watch watch;
    CHECK(!StaleMovePolicy::Stale(watch, 0.0f, 0.0f, 0.0f, 1000));
    CHECK(!StaleMovePolicy::Stale(watch, 0.0f, 0.0f, 3.0f, 1000 + StaleMovePolicy::STALE_MS + 5));
}

// BT-789 route walk -----------------------------------------------------------------------------------------------

TEST(route_walk_skips_a_near_point_after_the_refusal_time)
{
    RouteWalkPolicy::Refusal refusal;
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 4, 25.0f, true, 1000));
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 4, 25.0f, true, 1000 + RouteWalkPolicy::SKIP_AFTER_MS - 1));
    CHECK(RouteWalkPolicy::SkipRefusedPoint(refusal, 4, 25.0f, true, 1000 + RouteWalkPolicy::SKIP_AFTER_MS));
    // Started over: the next point needs its own refusal time.
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 5, 25.0f, true, 1000 + RouteWalkPolicy::SKIP_AFTER_MS + 10));
}

TEST(route_walk_leaves_a_far_point_to_the_stall_timer)
{
    RouteWalkPolicy::Refusal refusal;
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 2, 200.0f, true, 1000));
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 2, 200.0f, true, 1000 + 10 * RouteWalkPolicy::SKIP_AFTER_MS));
}

TEST(route_walk_never_skips_the_last_point)
{
    RouteWalkPolicy::Refusal refusal;
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 9, 5.0f, false, 1000));
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 9, 5.0f, false, 1000 + 10 * RouteWalkPolicy::SKIP_AFTER_MS));
}

TEST(route_walk_an_accepted_walk_clears_the_refusals)
{
    RouteWalkPolicy::Refusal refusal;
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 3, 10.0f, true, 1000));
    RouteWalkPolicy::Accepted(refusal);
    CHECK(!RouteWalkPolicy::SkipRefusedPoint(refusal, 3, 10.0f, true, 1000 + RouteWalkPolicy::SKIP_AFTER_MS + 1));
}

// BT-790 trace names ----------------------------------------------------------------------------------------------

TEST(move_far_trace_names_every_exit)
{
    CHECK(std::string(MoveFarTrace::Name(MoveFarTrace::Exit::LongLeg)) == "leg");
    CHECK(std::string(MoveFarTrace::Name(MoveFarTrace::Exit::None)) == "none");
    CHECK(std::string(MoveFarTrace::Name(MoveFarTrace::Exit::StaleRunReset)) == "stale-reset");
    CHECK(std::string(MoveFarTrace::Name(MoveFarTrace::Exit::NoMove)) == "nomove");
}
