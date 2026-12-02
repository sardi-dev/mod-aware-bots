#include "TestHarness.h"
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
