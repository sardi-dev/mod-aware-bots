#include "TestHarness.h"
#include <algorithm>
#include "FarTripBook.h"
#include "QuestHandInPolicy.h"
#include "QuestRetryPolicy.h"
#include "RouteWalkPolicy.h"
#include "TripSpotBook.h"

// BT-830 to BT-832: the quest travel rules measured on build 72.

namespace
{
constexpr uint32_t T0 = 1000000;
constexpr float FAR_YARDS = 2000.0f;
}  // namespace

// BT-830 ----------------------------------------------------------------------------------------------------------------

TEST(in_flight_far_trip_ends_when_its_spawn_is_closed)
{
    CHECK(FarTripBook::InFlightMustEnd(true, true, true, 11200.0f, false, FAR_YARDS));
    CHECK(FarTripBook::InFlightMustEnd(true, true, true, -1.0f, true, FAR_YARDS));
}

TEST(in_flight_trip_goes_on_while_the_spawn_is_open_or_the_switch_is_off)
{
    CHECK(!FarTripBook::InFlightMustEnd(true, true, false, 11200.0f, false, FAR_YARDS));
    CHECK(!FarTripBook::InFlightMustEnd(false, true, true, 11200.0f, false, FAR_YARDS));
}

TEST(in_flight_near_trip_is_never_held_by_the_book)
{
    // A trip that began near, and a far one whose bot has walked to within the far distance of the ender.
    CHECK(!FarTripBook::InFlightMustEnd(true, false, true, 600.0f, false, FAR_YARDS));
    CHECK(!FarTripBook::InFlightMustEnd(true, true, true, 1999.0f, false, FAR_YARDS));
    CHECK(FarTripBook::InFlightMustEnd(true, true, true, 2000.0f, false, FAR_YARDS));
}

TEST(a_closed_road_ending_is_no_stuck_reason_and_adds_no_book_failure)
{
    CHECK(!QuestRetryPolicy::IsStuckReason(QuestRetryPolicy::ENDER_CLOSED));
    CHECK(!FarTripBook::CountsAsUnreachable(QuestRetryPolicy::ENDER_CLOSED));
    QuestRetryPolicy::Failure failure;
    QuestRetryPolicy::RecordFailure(failure, T0, 1, 10, true, QuestRetryPolicy::IsStuckReason(QuestRetryPolicy::ENDER_CLOSED));
    CHECK(failure.tries == 1 && failure.stuck == 0);
}

// BT-831 ----------------------------------------------------------------------------------------------------------------

TEST(trip_spot_book_a_trip_that_ended_where_it_began_has_no_progress)
{
    CHECK(TripSpotBook::NoProgress(1, 1557.3f, -4440.8f, 1, 1557.3f, -4440.8f));
    CHECK(TripSpotBook::NoProgress(1, 1557.3f, -4440.8f, 1, 1570.0f, -4430.0f));
    CHECK(!TripSpotBook::NoProgress(1, 1557.3f, -4440.8f, 1, 1600.0f, -4400.0f));
    CHECK(!TripSpotBook::NoProgress(1, 0.0f, 0.0f, 0, 0.0f, 0.0f));
}

TEST(trip_spot_book_holds_a_spot_after_two_stationary_trips)
{
    TripSpotBook::Book book;
    CHECK(!TripSpotBook::Held(book, 1, 1557.3f, -4440.8f, T0));
    CHECK(!TripSpotBook::NoteStationary(book, 1, 1557.3f, -4440.8f, T0));
    CHECK(!TripSpotBook::Held(book, 1, 1557.3f, -4440.8f, T0 + 1000));
    // The second trip ended 30 yd from the first spot: the same place, and now it holds.
    CHECK(TripSpotBook::NoteStationary(book, 1, 1580.0f, -4430.0f, T0 + 60000));
    CHECK(TripSpotBook::Held(book, 1, 1557.3f, -4440.8f, T0 + 61000));
    CHECK(TripSpotBook::Held(book, 1, 1575.0f, -4440.0f, T0 + 61000));
    // The line is written once: a third trip does not report it again.
    CHECK(!TripSpotBook::NoteStationary(book, 1, 1557.3f, -4440.8f, T0 + 120000));
}

TEST(trip_spot_book_does_not_hold_other_places_or_maps)
{
    TripSpotBook::Book book;
    TripSpotBook::NoteStationary(book, 1, 100.0f, 100.0f, T0);
    TripSpotBook::NoteStationary(book, 1, 100.0f, 100.0f, T0 + 1000);
    CHECK(!TripSpotBook::Held(book, 1, 100.0f + TripSpotBook::SAME_SPOT_YARDS + 5.0f, 100.0f, T0 + 2000));
    CHECK(!TripSpotBook::Held(book, 0, 100.0f, 100.0f, T0 + 2000));
}

TEST(trip_spot_book_hold_ends_after_ten_minutes_and_the_count_starts_over)
{
    TripSpotBook::Book book;
    TripSpotBook::NoteStationary(book, 0, -1320.8f, -2438.1f, T0);
    TripSpotBook::NoteStationary(book, 0, -1320.8f, -2438.1f, T0 + 1000);
    CHECK(TripSpotBook::Held(book, 0, -1320.8f, -2438.1f, T0 + TripSpotBook::HOLD_MS - 1));
    CHECK(!TripSpotBook::Held(book, 0, -1320.8f, -2438.1f, T0 + 1000 + TripSpotBook::HOLD_MS));
    // A failure long after the last one is the first of a new count, not the second.
    CHECK(!TripSpotBook::NoteStationary(book, 0, -1320.8f, -2438.1f, T0 + 1000 + 2 * TripSpotBook::HOLD_MS));
    CHECK(!TripSpotBook::Held(book, 0, -1320.8f, -2438.1f, T0 + 1000 + 2 * TripSpotBook::HOLD_MS + 1));
}

TEST(trip_spot_book_a_hand_in_from_the_spot_clears_it)
{
    TripSpotBook::Book book;
    TripSpotBook::NoteStationary(book, 1, 5.0f, 5.0f, T0);
    TripSpotBook::NoteStationary(book, 1, 5.0f, 5.0f, T0 + 1);
    CHECK(TripSpotBook::Held(book, 1, 5.0f, 5.0f, T0 + 2));
    TripSpotBook::Forget(book, 1, 8.0f, 8.0f);
    CHECK(!TripSpotBook::Held(book, 1, 5.0f, 5.0f, T0 + 3));
}

TEST(trip_spot_book_keeps_four_spots_and_replaces_the_oldest)
{
    TripSpotBook::Book book;
    for (uint32_t i = 0; i < TripSpotBook::SLOTS + 1; ++i)
    {
        float const x = 1000.0f * float(i + 1);
        TripSpotBook::NoteStationary(book, 1, x, 0.0f, T0 + i);
        TripSpotBook::NoteStationary(book, 1, x, 0.0f, T0 + i);
    }
    CHECK(!TripSpotBook::Held(book, 1, 1000.0f, 0.0f, T0 + 10));
    CHECK(TripSpotBook::Held(book, 1, 5000.0f, 0.0f, T0 + 10));
    CHECK(TripSpotBook::Held(book, 1, 2000.0f, 0.0f, T0 + 10));
}

// BT-924 ----------------------------------------------------------------------------------------------------------------

namespace
{
// A give-up at Thelaea's Azuremyst spot (-3393.9,-12089.1).
uint32_t GiveUp(TripSpotBook::Book& book, uint32_t at, bool escalate)
{
    return TripSpotBook::NoteStationary(book, 530, -3393.9f, -12089.1f, at, escalate);
}
}  // namespace

TEST(trip_spot_book_with_the_switch_one_give_up_holds_the_spot)
{
    // Bramilion, Un'Goro (-7508.4,-1516.1): the first trip walked there and stood still, the next left from there.
    TripSpotBook::Book book;
    CHECK(TripSpotBook::NoteStationary(book, 1, -7508.4f, -1516.1f, T0, true) == TripSpotBook::HOLD_MS);
    CHECK(TripSpotBook::Held(book, 1, -7508.1f, -1514.9f, T0 + 1000));
    CHECK(!TripSpotBook::Held(book, 1, -7300.0f, -1514.9f, T0 + 1000));
    // Without the switch the first one still does not hold (BT-831).
    TripSpotBook::Book old;
    CHECK(TripSpotBook::NoteStationary(old, 1, -7508.4f, -1516.1f, T0, false) == 0);
    CHECK(!TripSpotBook::Held(old, 1, -7508.4f, -1516.1f, T0 + 1000));
}

TEST(trip_spot_book_a_spot_held_again_soon_after_doubles_its_hold_up_to_80_minutes)
{
    TripSpotBook::Book book;
    uint32_t at = T0;
    uint32_t expected = TripSpotBook::HOLD_MS;
    for (int hold = 0; hold < 6; ++hold)
    {
        uint32_t const length = GiveUp(book, at, true);
        CHECK(length == expected);
        CHECK(TripSpotBook::Held(book, 530, -3393.9f, -12089.1f, at + length - 1));
        CHECK(!TripSpotBook::Held(book, 530, -3393.9f, -12089.1f, at + length));
        // The next give-up comes five minutes of play after the hold ended.
        at += length + 5 * 60000;
        expected = std::min<uint32_t>(expected * 2, TripSpotBook::MAX_HOLD_MS);
    }
    CHECK(TripSpotBook::MAX_HOLD_MS == 80 * 60000);
}

TEST(trip_spot_book_without_the_switch_every_hold_is_ten_minutes)
{
    TripSpotBook::Book book;
    uint32_t at = T0;
    for (int hold = 0; hold < 4; ++hold)
    {
        GiveUp(book, at, false);
        CHECK(GiveUp(book, at + 60000, false) == TripSpotBook::HOLD_MS);
        at += 60000 + TripSpotBook::HOLD_MS + 5 * 60000;
    }
}

TEST(trip_spot_book_a_hold_long_after_the_last_one_starts_at_ten_minutes_again)
{
    TripSpotBook::Book book;
    CHECK(GiveUp(book, T0, true) == TripSpotBook::HOLD_MS);
    CHECK(GiveUp(book, T0 + TripSpotBook::HOLD_MS + TripSpotBook::REPEAT_MS, true) == TripSpotBook::HOLD_MS);
}

TEST(trip_spot_book_a_give_up_while_held_restarts_the_hold_and_logs_nothing)
{
    TripSpotBook::Book book;
    CHECK(GiveUp(book, T0, true) == TripSpotBook::HOLD_MS);
    uint32_t const during = T0 + 5 * 60000;
    CHECK(TripSpotBook::NoteStationary(book, 530, -3390.0f, -12085.0f, during, true) == 0);
    CHECK(TripSpotBook::Held(book, 530, -3393.9f, -12089.1f, during + TripSpotBook::HOLD_MS - 1));
    CHECK(!TripSpotBook::Held(book, 530, -3393.9f, -12089.1f, during + TripSpotBook::HOLD_MS));
}

TEST(quest_spot_reasons_are_the_stuck_ones_no_route_and_out_of_time)
{
    CHECK(QuestRetryPolicy::IsSpotReason(QuestRetryPolicy::STUCK_ON_THE_WAY));
    CHECK(QuestRetryPolicy::IsSpotReason(QuestRetryPolicy::STOOD_STILL));
    CHECK(QuestRetryPolicy::IsSpotReason(QuestRetryPolicy::TRANSPORT_WALK_STALLED));
    CHECK(QuestRetryPolicy::IsSpotReason(QuestRetryPolicy::TRANSPORT_WAIT_TIMED_OUT));
    CHECK(QuestRetryPolicy::IsSpotReason(QuestRetryPolicy::NO_ROUTE_TO_CONTINENT));
    CHECK(QuestRetryPolicy::IsSpotReason(QuestHandInPolicy::StepName(QuestHandInPolicy::Step::Expired)));
    CHECK(!QuestRetryPolicy::IsSpotReason(QuestRetryPolicy::ENDER_CLOSED));
    CHECK(!QuestRetryPolicy::IsSpotReason(QuestHandInPolicy::StepName(QuestHandInPolicy::Step::NotThere)));
    CHECK(!QuestRetryPolicy::IsSpotReason("left the ender's map"));
    CHECK(!QuestRetryPolicy::IsSpotReason(nullptr));
    // The new reasons are no stuck reasons: the quest retry book keeps its own delays for them.
    CHECK(!QuestRetryPolicy::IsStuckReason(QuestRetryPolicy::NO_ROUTE_TO_CONTINENT));
}

// BT-832 ----------------------------------------------------------------------------------------------------------------

TEST(route_walk_a_bot_that_does_not_move_gets_a_limited_number_of_skips)
{
    RouteWalkPolicy::Refusal refusal;
    uint32_t now = 1000;
    uint32_t skips = 0;
    for (std::size_t idx = 44; idx < 60; ++idx)
    {
        RouteWalkPolicy::SkipRefusedPoint(refusal, idx, 12.0f, true, now, 1557.3f, -4440.8f);
        now += RouteWalkPolicy::SKIP_AFTER_MS;
        if (RouteWalkPolicy::SkipRefusedPoint(refusal, idx, 12.0f, true, now, 1557.3f, -4440.8f))
            ++skips;
    }
    CHECK(skips == RouteWalkPolicy::MAX_STATIONARY_SKIPS);
}

TEST(route_walk_a_bot_that_moved_between_skips_keeps_its_skips)
{
    RouteWalkPolicy::Refusal refusal;
    uint32_t now = 1000;
    uint32_t skips = 0;
    for (std::size_t idx = 10; idx < 20; ++idx)
    {
        float const x = 100.0f + 10.0f * float(idx);
        RouteWalkPolicy::SkipRefusedPoint(refusal, idx, 12.0f, true, now, x, 0.0f);
        now += RouteWalkPolicy::SKIP_AFTER_MS;
        if (RouteWalkPolicy::SkipRefusedPoint(refusal, idx, 12.0f, true, now, x, 0.0f))
            ++skips;
    }
    CHECK(skips == 10);
}

TEST(route_walk_an_accepted_walk_gives_the_skips_back)
{
    RouteWalkPolicy::Refusal refusal;
    uint32_t now = 1000;
    for (std::size_t idx = 1; idx <= RouteWalkPolicy::MAX_STATIONARY_SKIPS + 1; ++idx)
    {
        RouteWalkPolicy::SkipRefusedPoint(refusal, idx, 12.0f, true, now, 0.0f, 0.0f);
        now += RouteWalkPolicy::SKIP_AFTER_MS;
        RouteWalkPolicy::SkipRefusedPoint(refusal, idx, 12.0f, true, now, 0.0f, 0.0f);
    }
    RouteWalkPolicy::Accepted(refusal);
    RouteWalkPolicy::SkipRefusedPoint(refusal, 90, 12.0f, true, now, 0.0f, 0.0f);
    now += RouteWalkPolicy::SKIP_AFTER_MS;
    CHECK(RouteWalkPolicy::SkipRefusedPoint(refusal, 90, 12.0f, true, now, 0.0f, 0.0f));
}

// Review before build 74: map 0 is Eastern Kingdoms, so "recorded" needs its own flag, not a non-zero map id.
TEST(trip_start_on_eastern_kingdoms_counts_as_recorded)
{
    QuestHandInPolicy::Trip trip;
    CHECK(!trip.startNoted);
    trip.startNoted = true;
    trip.startMap = 0;
    CHECK(trip.startNoted && trip.startMap == 0);
    trip = QuestHandInPolicy::Trip();
    CHECK(!trip.startNoted);
}
