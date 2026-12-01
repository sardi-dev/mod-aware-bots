#include "TestHarness.h"
#include "FarHandInPolicy.h"

using namespace FarHandInPolicy;

TEST(far_hand_in_a_trip_is_far_from_2000_yards_or_across_the_sea)
{
    CHECK(!IsFar(1999.0f, false));
    CHECK(IsFar(2000.0f, false));
    CHECK(IsFar(9000.0f, false));
    // A trip to another continent has no yard count.
    CHECK(IsFar(-1.0f, true));
    CHECK(IsFar(10.0f, true));
    CHECK(IsFar(1500.0f, false, 1000.0f));
}

TEST(far_hand_in_waits_while_other_quest_work_is_in_reach)
{
    CHECK(Defer(true, 3100.0f, false, 6, FAR_YARDS, [] { return true; }));
    CHECK(Defer(true, -1.0f, true, 6, FAR_YARDS, [] { return true; }));
    // Nothing else to do: the bot goes.
    CHECK(!Defer(true, 3100.0f, false, 6, FAR_YARDS, [] { return false; }));
}

TEST(far_hand_in_near_trips_and_the_off_switch_never_wait)
{
    bool asked = false;
    auto work = [&asked] { asked = true; return true; };
    CHECK(!Defer(true, 400.0f, false, 6, FAR_YARDS, work));
    CHECK(!Defer(true, 1999.0f, false, 6, FAR_YARDS, work));
    CHECK(!Defer(false, 5000.0f, false, 6, FAR_YARDS, work));
    // The quest log is not walked for a trip that does not wait anyway.
    CHECK(!asked);
}

TEST(far_hand_in_a_full_quest_log_stops_waiting)
{
    bool asked = false;
    auto work = [&asked] { asked = true; return true; };
    CHECK(Defer(true, 5000.0f, false, FULL_LOG_QUESTS - 1, FAR_YARDS, work));
    asked = false;
    CHECK(!Defer(true, 5000.0f, false, FULL_LOG_QUESTS, FAR_YARDS, work));
    CHECK(!asked);
}

TEST(far_hand_in_log_line_is_throttled_per_bot_and_quest)
{
    CHECK(DeferLogDue(0, 5000));
    CHECK(!DeferLogDue(1000, 1000 + DEFER_LOG_GAP_MS - 1));
    CHECK(DeferLogDue(1000, 1000 + DEFER_LOG_GAP_MS));
    // The millisecond clock wraps.
    CHECK(DeferLogDue(0xFFFFFF00u, 0xFFFFFF00u + DEFER_LOG_GAP_MS));
}
