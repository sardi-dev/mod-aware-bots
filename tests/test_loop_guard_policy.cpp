#include "TestHarness.h"
#include <string>
#include "LoopGuardPolicy.h"
#include "TransportWalkPolicy.h"

// BT-891 and BT-892: the loop guard and the dock approach, with the spots of the build 78 log.

namespace
{
using LoopGuardPolicy::Kind;
constexpr uint32_t T0 = 5000000;
constexpr uint32_t MIN = 60 * 1000;
}  // namespace

// BT-892 -----------------------------------------------------------------------------------------------------------------

TEST(loop_guard_one_stall_trips_and_holds_the_route_point_from_anywhere)
{
    // Vosnin, Orgrimmar terrace (1993.1,-4309.3,79.4) -> route point (1929.6,-4297.3,24.5), seven times in four hours.
    TripSpotBook::Book book;
    LoopGuardPolicy::Verdict const v =
        LoopGuardPolicy::NoteFailure(book, Kind::WalkStall, 1, 1993.1f, -4309.3f, 1929.6f, -4297.3f, 24.5f, T0);
    CHECK(v.tripped);
    CHECK(!v.alreadyHeld);
    CHECK(v.holdMs == LoopGuardPolicy::HOLD_MS);
    // Held for a route that reaches it from another start, a few yards off the exact point.
    CHECK(LoopGuardPolicy::GoalHeld(book, 1, 1500.0f, -4400.0f, 1932.0f, -4300.0f, 25.0f, T0 + 10 * MIN));
    // Not on another map, not on another level, not after the hold.
    CHECK(!LoopGuardPolicy::GoalHeld(book, 0, 1500.0f, -4400.0f, 1929.6f, -4297.3f, 24.5f, T0 + MIN));
    CHECK(!LoopGuardPolicy::GoalHeld(book, 1, 1500.0f, -4400.0f, 1929.6f, -4297.3f, 79.0f, T0 + MIN));
    CHECK(!LoopGuardPolicy::GoalHeld(book, 1, 1500.0f, -4400.0f, 1929.6f, -4297.3f, 24.5f,
                                     T0 + LoopGuardPolicy::HOLD_MS));
}

TEST(loop_guard_refused_walks_trip_on_the_third_within_the_window)
{
    // Koyith, Undercity (1557.9,242.9,-49.9): the same route point refused twelve times in six hours.
    TripSpotBook::Book book;
    CHECK(!LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 1557.9f, 242.9f, 1563.5f, 247.5f, -42.4f, T0).tripped);
    LoopGuardPolicy::Verdict const second =
        LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 1558.5f, 243.0f, 1563.5f, 247.5f, -42.4f, T0 + MIN);
    CHECK(!second.tripped);
    CHECK(second.fails == 2);
    CHECK(!LoopGuardPolicy::GoalHeld(book, 0, 1557.9f, 242.9f, 1563.5f, 247.5f, -42.4f, T0 + MIN));
    LoopGuardPolicy::Verdict const third =
        LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 1557.0f, 242.0f, 1563.5f, 247.5f, -42.4f, T0 + 3 * MIN);
    CHECK(third.tripped);
    CHECK(third.loopMs == 3 * MIN);
    CHECK(LoopGuardPolicy::GoalHeld(book, 0, 1557.9f, 242.9f, 1563.5f, 247.5f, -42.4f, T0 + 4 * MIN));
}

TEST(loop_guard_refusals_outside_the_window_start_a_new_count)
{
    TripSpotBook::Book book;
    LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 10.0f, 10.0f, 20.0f, 20.0f, 0.0f, T0);
    LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 10.0f, 10.0f, 20.0f, 20.0f, 0.0f, T0 + MIN);
    LoopGuardPolicy::Verdict const late = LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 10.0f, 10.0f, 20.0f,
                                                                       20.0f, 0.0f, T0 + LoopGuardPolicy::WINDOW_MS + MIN);
    CHECK(!late.tripped);
    CHECK(late.fails == 1);
}

TEST(loop_guard_refusals_from_another_spot_count_apart)
{
    TripSpotBook::Book book;
    LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 10.0f, 10.0f, 50.0f, 50.0f, 0.0f, T0);
    LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 10.0f, 10.0f, 50.0f, 50.0f, 0.0f, T0 + 1000);
    // 25 yd away: another spot, its own count.
    CHECK(!LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 35.0f, 10.0f, 50.0f, 50.0f, 0.0f, T0 + 2000).tripped);
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 0, 12.0f, 11.0f, 50.0f, 50.0f, 0.0f, T0 + 3000).tripped);
}

TEST(loop_guard_stood_still_holds_the_destination_only_near_the_spot)
{
    // Toravun stood still seven times at (472.8,276.5,69.0) toward one far destination.
    TripSpotBook::Book book;
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::StoodStill, 1, 472.8f, 276.5f, 2109.8f, 1571.8f, 343.9f, T0).tripped);
    CHECK(LoopGuardPolicy::GoalHeld(book, 1, 480.0f, 290.0f, 2109.8f, 1571.8f, 343.9f, T0 + MIN));
    // From 100 yd away another road may reach it.
    CHECK(!LoopGuardPolicy::GoalHeld(book, 1, 572.8f, 276.5f, 2109.8f, 1571.8f, 343.9f, T0 + MIN));
}

TEST(loop_guard_failure_at_a_held_goal_ends_the_task_and_doubles_the_hold)
{
    TripSpotBook::Book book;
    LoopGuardPolicy::NoteFailure(book, Kind::DockStall, 1, 1833.3f, -4391.6f, 1833.5f, -4391.5f, 135.3f, T0);
    LoopGuardPolicy::Verdict const again =
        LoopGuardPolicy::NoteFailure(book, Kind::DockStall, 1, 1830.0f, -4390.0f, 1833.5f, -4391.5f, 135.3f, T0 + MIN);
    CHECK(again.tripped);
    CHECK(again.alreadyHeld);
    CHECK(again.holdMs == 2 * LoopGuardPolicy::HOLD_MS);
    CHECK(LoopGuardPolicy::GoalHeld(book, 1, 0.0f, 0.0f, 1833.5f, -4391.5f, 135.3f, T0 + MIN + LoopGuardPolicy::HOLD_MS + MIN));
}

TEST(loop_guard_iwald_build_79_held_goals_double_instead_of_hold_0m)
{
    // Iwald, Dustwallow Marsh (-4517.0,-3488.8,35.1), build 79 (times as seconds after 11:00:00):
    // 11:04:11 camp A hold=30m; 11:23:50 camp B hold=30m; 11:44:23 camp B again, logged "hold=0m held_before=1";
    // 12:24:33 camp A again hold=60m (after its hold, a repeat); 12:50:50 camp A again, logged "hold=0m held_before=1".
    auto at = [](uint32_t secondsAfter11) { return T0 + secondsAfter11 * 1000; };
    float const x = -4517.0f, y = -3488.8f;
    TripSpotBook::Book book;
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::StoodStill, 1, x, y, -3620.8f, -4457.4f, 14.2f, at(251)).holdMs ==
          LoopGuardPolicy::HOLD_MS);
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::StoodStill, 1, x, y, -4624.9f, -3176.2f, 41.7f, at(1430)).holdMs ==
          LoopGuardPolicy::HOLD_MS);
    LoopGuardPolicy::Verdict const b2 =
        LoopGuardPolicy::NoteFailure(book, Kind::StoodStill, 1, x, y, -4624.9f, -3176.2f, 41.7f, at(2663));
    CHECK(b2.alreadyHeld);
    CHECK(b2.holdMs == 60u * MIN);
    LoopGuardPolicy::Verdict const a2 =
        LoopGuardPolicy::NoteFailure(book, Kind::StoodStill, 1, x, y, -3620.8f, -4457.4f, 14.2f, at(5073));
    CHECK(!a2.alreadyHeld);
    CHECK(a2.holdMs == 60u * MIN);
    LoopGuardPolicy::Verdict const a3 =
        LoopGuardPolicy::NoteFailure(book, Kind::StoodStill, 1, x, y, -3620.8f, -4457.4f, 14.2f, at(6650));
    CHECK(a3.alreadyHeld);
    CHECK(a3.holdMs == LoopGuardPolicy::MAX_HOLD_MS);
}

TEST(loop_guard_second_trip_from_one_spot_within_an_hour_means_stuck_there)
{
    // Iwald: trips at 11:04:11 and 11:23:50 from exactly the same spot, each for another camp.
    TripSpotBook::Book book;
    CHECK(!LoopGuardPolicy::NoteTripSpot(book, 1, -4517.0f, -3488.8f, T0));
    CHECK(LoopGuardPolicy::NoteTripSpot(book, 1, -4517.0f, -3488.8f, T0 + 19 * MIN + 39 * 1000));
    // 8 yd off is still the spot; 15 yd off or another map is not.
    CHECK(LoopGuardPolicy::NoteTripSpot(book, 1, -4511.0f, -3483.5f, T0 + 25 * MIN));
    CHECK(!LoopGuardPolicy::NoteTripSpot(book, 1, -4502.0f, -3488.8f, T0 + 26 * MIN));
    CHECK(!LoopGuardPolicy::NoteTripSpot(book, 0, -4517.0f, -3488.8f, T0 + 27 * MIN));
}

TEST(loop_guard_trips_from_one_spot_more_than_an_hour_apart_are_not_stuck)
{
    TripSpotBook::Book book;
    CHECK(!LoopGuardPolicy::NoteTripSpot(book, 1, 100.0f, 100.0f, T0));
    CHECK(!LoopGuardPolicy::NoteTripSpot(book, 1, 100.0f, 100.0f, T0 + LoopGuardPolicy::STUCK_SPOT_MS));
    // The slots keep the newest spots: four other spots push the oldest out.
    for (uint32_t i = 0; i < TripSpotBook::GUARD_SPOT_SLOTS; ++i)
        LoopGuardPolicy::NoteTripSpot(book, 1, 500.0f + 100.0f * float(i), 0.0f, T0 + LoopGuardPolicy::STUCK_SPOT_MS + i + 1);
    CHECK(!LoopGuardPolicy::NoteTripSpot(book, 1, 100.0f, 100.0f, T0 + LoopGuardPolicy::STUCK_SPOT_MS + 10));
}

TEST(loop_guard_recovery_choice)
{
    using LoopGuardPolicy::Recovery;
    CHECK(LoopGuardPolicy::ChooseRecovery(false, false, true) == Recovery::Pause);
    CHECK(LoopGuardPolicy::ChooseRecovery(false, true, true) == Recovery::Pause);
    CHECK(LoopGuardPolicy::ChooseRecovery(true, false, true) == Recovery::UnseenTeleport);
    CHECK(LoopGuardPolicy::ChooseRecovery(true, true, true) == Recovery::StepAside);
    // A quest trip never teleports (BT-210).
    CHECK(LoopGuardPolicy::ChooseRecovery(true, false, false) == Recovery::StepAside);
    CHECK(!LoopGuardPolicy::CountsForSpot(Kind::WalkRefused));
    CHECK(LoopGuardPolicy::CountsForSpot(Kind::StoodStill));
    CHECK(LoopGuardPolicy::CountsForSpot(Kind::DockStall));
    CHECK(std::string(LoopGuardPolicy::RecoveryName(Recovery::UnseenTeleport)) == "unstuck-teleport");
}

TEST(loop_guard_hold_doubles_on_a_repeat_soon_after_and_is_capped)
{
    TripSpotBook::Book book;
    uint32_t t = T0;
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::WalkStall, 1, 0.0f, 0.0f, 30.0f, 0.0f, 0.0f, t).holdMs ==
          LoopGuardPolicy::HOLD_MS);
    t += LoopGuardPolicy::HOLD_MS + MIN;
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::WalkStall, 1, 0.0f, 0.0f, 30.0f, 0.0f, 0.0f, t).holdMs ==
          2 * LoopGuardPolicy::HOLD_MS);
    t += 2 * LoopGuardPolicy::HOLD_MS + MIN;
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::WalkStall, 1, 0.0f, 0.0f, 30.0f, 0.0f, 0.0f, t).holdMs ==
          LoopGuardPolicy::MAX_HOLD_MS);
    t += LoopGuardPolicy::MAX_HOLD_MS + MIN;
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::WalkStall, 1, 0.0f, 0.0f, 30.0f, 0.0f, 0.0f, t).holdMs ==
          LoopGuardPolicy::MAX_HOLD_MS);
    // Long after the last hold the goal starts over at the base hold.
    t += LoopGuardPolicy::MAX_HOLD_MS + LoopGuardPolicy::REPEAT_MS + MIN;
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::WalkStall, 1, 0.0f, 0.0f, 30.0f, 0.0f, 0.0f, t).holdMs ==
          LoopGuardPolicy::HOLD_MS);
}

TEST(loop_guard_route_point_stalled_again_from_another_spot_doubles_its_hold)
{
    // The dock is held from anywhere; after the hold a stall from 25 yd away is the same loop.
    TripSpotBook::Book book;
    LoopGuardPolicy::NoteFailure(book, Kind::DockStall, 1, 1833.3f, -4391.6f, 1833.5f, -4391.5f, 135.3f, T0);
    uint32_t const t = T0 + LoopGuardPolicy::HOLD_MS + MIN;
    LoopGuardPolicy::Verdict const again =
        LoopGuardPolicy::NoteFailure(book, Kind::DockStall, 1, 1858.0f, -4391.6f, 1833.5f, -4391.5f, 135.3f, t);
    CHECK(again.tripped);
    CHECK(again.holdMs == 2 * LoopGuardPolicy::HOLD_MS);
}

TEST(loop_guard_stood_still_from_another_spot_counts_apart)
{
    // A spot-bound goal (stood still) from 100 yd away is a new loop with the base hold.
    TripSpotBook::Book book;
    LoopGuardPolicy::NoteFailure(book, Kind::StoodStill, 1, 0.0f, 0.0f, 900.0f, 0.0f, 0.0f, T0);
    uint32_t const t = T0 + LoopGuardPolicy::HOLD_MS + MIN;
    CHECK(LoopGuardPolicy::NoteFailure(book, Kind::StoodStill, 1, 100.0f, 0.0f, 900.0f, 0.0f, 0.0f, t).holdMs ==
          LoopGuardPolicy::HOLD_MS);
}

TEST(loop_guard_full_book_keeps_the_held_goals)
{
    TripSpotBook::Book book;
    // One held goal, then more counting refusals than there are slots.
    LoopGuardPolicy::NoteFailure(book, Kind::WalkStall, 1, 0.0f, 0.0f, 500.0f, 500.0f, 0.0f, T0);
    for (uint32_t i = 0; i < TripSpotBook::GOAL_SLOTS + 4; ++i)
        LoopGuardPolicy::NoteFailure(book, Kind::WalkRefused, 1, 0.0f, 0.0f, 100.0f * float(i + 1), 0.0f, 0.0f,
                                     T0 + 1000 * (i + 1));
    CHECK(LoopGuardPolicy::GoalHeld(book, 1, 0.0f, 0.0f, 500.0f, 500.0f, 0.0f, T0 + MIN));
    CHECK(LoopGuardPolicy::AnyHeld(book, T0 + MIN));
    CHECK(!LoopGuardPolicy::AnyHeld(book, T0 + LoopGuardPolicy::HOLD_MS + MIN));
}

TEST(loop_guard_kinds_and_idle)
{
    CHECK(LoopGuardPolicy::KindOfStall("dock-walk-stall") == Kind::DockStall);
    CHECK(LoopGuardPolicy::KindOfStall("taxi-walk-stall") == Kind::TaxiStall);
    CHECK(LoopGuardPolicy::KindOfStall("portal-walk-stall") == Kind::PortalStall);
    CHECK(LoopGuardPolicy::KindOfStall("walk-stall") == Kind::WalkStall);
    CHECK(LoopGuardPolicy::KindOfStall(nullptr) == Kind::WalkStall);
    CHECK(LoopGuardPolicy::IdleMs(0) == LoopGuardPolicy::IDLE_MIN_MS);
    CHECK(LoopGuardPolicy::IdleMs(LoopGuardPolicy::IDLE_MAX_MS - LoopGuardPolicy::IDLE_MIN_MS) ==
          LoopGuardPolicy::IDLE_MAX_MS);
    CHECK(LoopGuardPolicy::IdleMs(0xFFFFFFFFu) <= LoopGuardPolicy::IDLE_MAX_MS);
    int sits = 0;
    for (uint32_t r = 0; r < 1000; ++r)
        sits += LoopGuardPolicy::IdleSits(r) ? 1 : 0;
    CHECK(sits > 400 && sits < 600);
}

// BT-891 -----------------------------------------------------------------------------------------------------------------

namespace
{
// The Orgrimmar tower ramp to the Undercity zeppelin dock (travel node 1941), from the foot to the platform: the walk
// link path 3781 -> 1941 from point 14 on.
std::vector<TransportWalkPolicy::Point> OrgrimmarRamp()
{
    return {{1829.9f, -4384.5f, 104.1f}, {1842.4f, -4392.9f, 103.9f}, {1849.5f, -4400.4f, 104.0f},
            {1853.6f, -4412.4f, 107.5f}, {1863.5f, -4404.9f, 112.3f}, {1856.0f, -4395.9f, 117.3f},
            {1844.0f, -4404.3f, 123.6f}, {1856.0f, -4403.1f, 134.9f}, {1840.0f, -4399.9f, 135.5f},
            {1838.7f, -4400.5f, 135.5f}, {1833.5f, -4391.5f, 135.3f}};
}
}  // namespace

TEST(dock_approach_engages_only_near_the_dock_on_another_level)
{
    // Under the platform: 0.1 yd in 2D, 31.6 yd below.
    CHECK(TransportWalkPolicy::OnAnotherLevelBelowDock(0.1f, -31.6f));
    // The Exodar pier: a bot in the water 16.6 yd below the dock node.
    CHECK(TransportWalkPolicy::OnAnotherLevelBelowDock(1.7f, -16.6f));
    CHECK(!TransportWalkPolicy::OnAnotherLevelBelowDock(0.1f, -11.0f));
    CHECK(!TransportWalkPolicy::OnAnotherLevelBelowDock(25.0f, -31.6f));
}

TEST(dock_approach_walks_the_ramp_point_by_point_from_the_tower_foot)
{
    std::vector<TransportWalkPolicy::Point> const ramp = OrgrimmarRamp();
    // Gritake / Vosnin at the foot: the nearest ramp point on his level is (1829.9,-4384.5) or (1842.4,-4392.9); the
    // next one up the path is the target, never the platform 31 yd above.
    int const first = TransportWalkPolicy::NextApproachPoint(ramp, {1833.3f, -4391.6f, 103.7f});
    CHECK(first == 1 || first == 2);
    // Half way up the ramp at z 112.
    CHECK(TransportWalkPolicy::NextApproachPoint(ramp, {1863.0f, -4405.0f, 112.0f}) == 5);
    // On the platform the dock node itself is next.
    CHECK(TransportWalkPolicy::NextApproachPoint(ramp, {1839.0f, -4400.0f, 135.5f}) == 10);
    CHECK(TransportWalkPolicy::NextApproachPoint(ramp, {1833.6f, -4391.6f, 135.3f}) == 10);
}

TEST(dock_approach_finds_nothing_off_the_ramp_level)
{
    std::vector<TransportWalkPolicy::Point> const ramp = OrgrimmarRamp();
    // In the water far below, or far from the ramp: give up at once instead of pacing.
    CHECK(TransportWalkPolicy::NextApproachPoint(ramp, {1833.3f, -4391.6f, 80.0f}) == -1);
    CHECK(TransportWalkPolicy::NextApproachPoint(ramp, {1900.0f, -4300.0f, 104.0f}) == -1);
    CHECK(TransportWalkPolicy::NextApproachPoint({}, {0.0f, 0.0f, 0.0f}) == -1);
}

TEST(dock_approach_stalls_after_thirty_seconds_without_a_new_point)
{
    CHECK(!TransportWalkPolicy::ApproachStalled(T0, T0 + TransportWalkPolicy::APPROACH_STALL_MS));
    CHECK(TransportWalkPolicy::ApproachStalled(T0, T0 + TransportWalkPolicy::APPROACH_STALL_MS + 1));
    // Across the clock wrap.
    CHECK(!TransportWalkPolicy::ApproachStalled(0xFFFFF000u, 0x00001000u));
}

TEST(dock_approach_picks_the_walk_path_that_starts_on_the_bots_level)
{
    std::vector<TransportWalkPolicy::Point> const ramp = OrgrimmarRamp();
    // A second path that only runs over the platform level.
    std::vector<TransportWalkPolicy::Point> const deck = {{1880.8f, -4435.3f, 135.3f}, {1866.9f, -4418.9f, 135.6f},
                                                          {1833.5f, -4391.5f, 135.3f}};
    CHECK(TransportWalkPolicy::PickApproachPath({deck, ramp}, {1833.3f, -4391.6f, 103.7f}) == 1);
    CHECK(TransportWalkPolicy::PickApproachPath({deck}, {1833.3f, -4391.6f, 103.7f}) == -1);
    CHECK(TransportWalkPolicy::PickApproachPath({}, {1833.3f, -4391.6f, 103.7f}) == -1);
}

TEST(loop_guard_an_auction_or_quest_trip_never_teleports)
{
    using LoopGuardPolicy::Recovery;
    // Stuck at one spot, nobody in sight: a camp trip teleports; an auction trip (ended before the guard ran, so the
    // caller passes what it read first) or a quest trip steps aside.
    CHECK(LoopGuardPolicy::TeleportAllowed(false, false, true));
    CHECK(!LoopGuardPolicy::TeleportAllowed(false, true, true));
    CHECK(!LoopGuardPolicy::TeleportAllowed(true, false, true));
    CHECK(!LoopGuardPolicy::TeleportAllowed(false, false, false));
    CHECK(LoopGuardPolicy::ChooseRecovery(true, false, LoopGuardPolicy::TeleportAllowed(false, true, true)) ==
          Recovery::StepAside);
    CHECK(LoopGuardPolicy::ChooseRecovery(true, false, LoopGuardPolicy::TeleportAllowed(true, false, true)) ==
          Recovery::StepAside);
    CHECK(LoopGuardPolicy::ChooseRecovery(true, false, LoopGuardPolicy::TeleportAllowed(false, false, true)) ==
          Recovery::UnseenTeleport);
}

// BT-925 -----------------------------------------------------------------------------------------------------------------

TEST(loop_guard_an_unreached_errand_target_is_held_near_the_spot_only)
{
    // Koyith, Undercity: stood in a one-polygon pocket at (1557.3,238.1,-49.8), 21 yd short of an auctioneer, 18 times.
    TripSpotBook::Book book;
    LoopGuardPolicy::Verdict const v = LoopGuardPolicy::NoteFailure(book, Kind::ErrandUnreached, 0, 1557.3f, 238.1f,
                                                                    1576.0f, 246.0f, -52.0f, T0);
    CHECK(v.tripped);
    CHECK(v.holdMs == LoopGuardPolicy::HOLD_MS);
    CHECK(std::string(LoopGuardPolicy::KindName(Kind::ErrandUnreached)) == "errand-unreached");
    CHECK(LoopGuardPolicy::CountsForSpot(Kind::ErrandUnreached));
    // The errand search from the pocket skips the auctioneer; from the other side of the auction hall it does not.
    CHECK(LoopGuardPolicy::GoalHeld(book, 0, 1557.9f, 242.9f, 1576.0f, 246.0f, -52.0f, T0 + MIN));
    CHECK(!LoopGuardPolicy::GoalHeld(book, 0, 1620.0f, 240.0f, 1576.0f, 246.0f, -52.0f, T0 + MIN));
    // Back at the pocket after the hold, missed again soon after: the hold doubles.
    LoopGuardPolicy::Verdict const again = LoopGuardPolicy::NoteFailure(
        book, Kind::ErrandUnreached, 0, 1557.5f, 238.5f, 1576.0f, 246.0f, -52.0f, T0 + LoopGuardPolicy::HOLD_MS + 5 * MIN);
    CHECK(again.tripped);
    CHECK(again.holdMs == 2 * LoopGuardPolicy::HOLD_MS);
}

TEST(loop_guard_an_errand_that_walked_200_yd_then_stuck_21_yd_short_counts_unreached)
{
    // Koyith (BT-925): picked the Undercity auctioneer 221 yd away, walked to 21 yd in about 30 s, then stood in a
    // one-polygon pocket for the rest of the 300 s errand, moving=0.
    LoopGuardPolicy::ErrandStretch stretch;
    uint32_t clock = T0;
    LoopGuardPolicy::StartErrandStretch(stretch, 221.0f, clock);
    for (float d = 221.0f; d > 21.0f; d -= 20.0f, clock += 3000)
        LoopGuardPolicy::NoteErrandDistance(stretch, d, clock);
    for (; clock < T0 + 300000; clock += 2000)
        LoopGuardPolicy::NoteErrandDistance(stretch, 21.0f + float(clock % 3) * 0.3f, clock);
    CHECK(stretch.stalled);
    bool const old = LoopGuardPolicy::ErrandOldEnough(stretch, clock);
    CHECK(old);
    CHECK(LoopGuardPolicy::ErrandUnreached(old, stretch.stalled, true, false, false, false, false));
    // The same while pacing in the pocket (moving, but never nearer).
    CHECK(LoopGuardPolicy::ErrandUnreached(old, stretch.stalled, true, true, false, false, false));
}

TEST(loop_guard_an_errand_still_closing_in_is_not_unreached)
{
    LoopGuardPolicy::ErrandStretch stretch;
    LoopGuardPolicy::StartErrandStretch(stretch, 90.0f, T0);
    LoopGuardPolicy::NoteErrandDistance(stretch, 60.0f, T0 + 20000);
    LoopGuardPolicy::NoteErrandDistance(stretch, 40.0f, T0 + 35000);
    LoopGuardPolicy::NoteErrandDistance(stretch, 30.0f, T0 + 50000);
    CHECK(!stretch.stalled);
    bool const old = LoopGuardPolicy::ErrandOldEnough(stretch, T0 + 50000);
    // Walking when the errand ran out: no loop.
    CHECK(!LoopGuardPolicy::ErrandUnreached(old, stretch.stalled, true, true, false, false, false));
    // Standing short of the target at the end counts.
    CHECK(LoopGuardPolicy::ErrandUnreached(old, stretch.stalled, true, false, false, false, false));
    // Within reach and not stalled: no loop.
    CHECK(!LoopGuardPolicy::ErrandUnreached(old, stretch.stalled, false, false, false, false, false));
    // No sample at all: never stalled.
    LoopGuardPolicy::ErrandStretch none;
    CHECK(!none.stalled);
    CHECK(!LoopGuardPolicy::ErrandOldEnough(none, T0 + 600000));
}

TEST(loop_guard_a_detour_that_comes_back_nearer_is_progress)
{
    // 50 yd, a walk around a ramp out to 80 yd, then back to 45 yd: the last window brought it 35 yd nearer.
    LoopGuardPolicy::ErrandStretch stretch;
    LoopGuardPolicy::StartErrandStretch(stretch, 100.0f, T0);
    LoopGuardPolicy::NoteErrandDistance(stretch, 50.0f, T0 + 30000);
    LoopGuardPolicy::NoteErrandDistance(stretch, 80.0f, T0 + 45000);
    LoopGuardPolicy::NoteErrandDistance(stretch, 45.0f, T0 + 60000);
    CHECK(!stretch.stalled);
    // The ramp window itself (50 -> 80 yd) is a stall, but the next window decides.
    LoopGuardPolicy::ErrandStretch ramp;
    LoopGuardPolicy::StartErrandStretch(ramp, 50.0f, T0);
    LoopGuardPolicy::NoteErrandDistance(ramp, 80.0f, T0 + 30000);
    CHECK(ramp.stalled);
    LoopGuardPolicy::NoteErrandDistance(ramp, 45.0f, T0 + 60000);
    CHECK(!ramp.stalled);
}

TEST(loop_guard_a_gap_in_the_samples_gives_no_verdict)
{
    // A quest giver on the way: no errand samples for 3 minutes, then the bot is back 10 yd farther.
    LoopGuardPolicy::ErrandStretch stretch;
    LoopGuardPolicy::StartErrandStretch(stretch, 60.0f, T0);
    LoopGuardPolicy::NoteErrandDistance(stretch, 70.0f, T0 + 180000);
    CHECK(!stretch.stalled);
}

TEST(loop_guard_an_errand_picked_just_before_the_status_ends_is_not_judged)
{
    LoopGuardPolicy::ErrandStretch stretch;
    LoopGuardPolicy::StartErrandStretch(stretch, 60.0f, T0);
    bool const old = LoopGuardPolicy::ErrandOldEnough(stretch, T0 + 2000);
    CHECK(!old);
    CHECK(!LoopGuardPolicy::ErrandUnreached(old, false, true, false, false, false, false));
    CHECK(LoopGuardPolicy::ErrandOldEnough(stretch, T0 + 30000));
}

TEST(loop_guard_a_seated_eating_or_resting_bot_never_counts_an_errand_unreached)
{
    CHECK(!LoopGuardPolicy::ErrandUnreached(true, true, true, false, true, false, false));
    CHECK(!LoopGuardPolicy::ErrandUnreached(true, true, true, false, false, true, false));
    CHECK(!LoopGuardPolicy::ErrandUnreached(true, true, true, false, false, false, true));
}
