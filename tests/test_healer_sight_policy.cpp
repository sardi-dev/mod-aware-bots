#include "TestHarness.h"
#include "HealerSightPolicy.h"

using namespace HealerSightPolicy;

namespace
{
Facts Member(std::uint64_t id, std::uint32_t pct, std::uint32_t unseenMs, bool tank = false)
{
    Facts f;
    f.id = id;
    f.healthPct = pct;
    f.unseenMs = unseenMs;
    f.isTank = tank;
    return f;
}
}  // namespace

TEST(healer_sight_thresholds_grow_with_the_tier)
{
    CHECK(ThresholdPct(false, false, false) == 60);
    CHECK(ThresholdPct(false, true, false) == 75);
    CHECK(ThresholdPct(false, true, true) == 90);
    CHECK(ThresholdPct(true, false, false) == 75);
    CHECK(ThresholdPct(true, true, false) == 90);
    CHECK(ThresholdPct(true, true, true) == 100);
}

TEST(healer_sight_waits_a_few_seconds_before_stepping)
{
    Facts group[] = { Member(1, 37, UNSEEN_MS - 1) };
    CHECK(Choose(group, 1, false, false) == -1);
    group[0].unseenMs = UNSEEN_MS;
    CHECK(Choose(group, 1, false, false) == 0);
}

TEST(healer_sight_ignores_a_member_above_the_threshold)
{
    Facts group[] = { Member(1, 60, 9000), Member(2, 80, 9000) };
    CHECK(Choose(group, 2, false, false) == -1);
    // 60 is at the core line (not under it) but under the good tier's 75.
    CHECK(Choose(group, 2, true, false) == 0);
    group[0].healthPct = 75;
    CHECK(Choose(group, 2, true, false) == -1);
    group[0].healthPct = 74;
    CHECK(Choose(group, 2, true, false) == 0);
    CHECK(Choose(group, 2, true, true) == 0);
    group[1].healthPct = 80;
    group[0].healthPct = 95;
    CHECK(Choose(group, 2, true, true) == 1);
}

TEST(healer_sight_tank_first_then_lowest_health)
{
    Facts group[] = { Member(1, 20, 9000), Member(2, 70, 9000, true), Member(3, 10, 9000) };
    CHECK(Choose(group, 3, false, false) == 1);
    // A tank that is seen is not a candidate: the lowest member is.
    group[1].unseenMs = 0;
    CHECK(Choose(group, 3, false, false) == 2);
    // A tank above his threshold gives way to the hurt members.
    group[1].unseenMs = 9000;
    group[1].healthPct = 80;
    CHECK(Choose(group, 3, false, false) == 2);
    // Equal health: the first listed.
    group[2].healthPct = 20;
    CHECK(Choose(group, 3, false, false) == 0);
}

TEST(healer_sight_unseen_tracker_counts_and_resets)
{
    UnseenTracker tracker;
    CHECK(tracker.Update(7, true, 1000) == 0);
    CHECK(tracker.Update(7, true, 3500) == 2500);
    CHECK(tracker.Update(7, false, 4000) == 0);
    CHECK(tracker.Update(7, true, 6000) == 0);
    CHECK(tracker.Update(7, true, 9100) == 3100);
    // A member seen from the start never takes a slot.
    CHECK(tracker.Update(8, false, 1000) == 0);
}

TEST(healer_sight_unseen_tracker_reuses_the_slot_read_longest_ago)
{
    UnseenTracker tracker;
    for (std::uint64_t id = 1; id <= UnseenTracker::CAPACITY; ++id)
        tracker.Update(id, true, 1000 * std::uint32_t(id));
    // A ninth member evicts member 1 (read first); the others keep their clocks.
    CHECK(tracker.Update(99, true, 20000) == 0);
    CHECK(tracker.Update(2, true, 20000) == 18000);
    CHECK(tracker.Update(1, true, 21000) == 0);
}

TEST(healer_sight_rings_stay_inside_the_heal_reach_and_the_cap)
{
    CHECK_NEAR(RingYards(25.0f, 0), 10.0f, 0.001);
    CHECK(RingYards(25.0f, RINGS - 1) < 25.0f);
    CHECK(RingYards(80.0f, RINGS - 1) < SPOT_RANGE_CAP_YARDS);
    CHECK(SPOT_COUNT == 36);
}

TEST(healer_sight_floor_test_is_wider_than_the_pull_s)
{
    CHECK(SpotFloorOk(180.0f, 175.0f));
    CHECK(SpotFloorOk(180.0f, 188.0f));
    CHECK(!SpotFloorOk(180.0f, 189.0f));
}

TEST(healer_sight_orders_both_sight_before_near_and_drops_blind_or_hazard_spots)
{
    Spot spots[6];
    spots[0] = { 0, 0, 0, 30.0f, true, true, false };    // sees both, far
    spots[1] = { 0, 0, 0, 5.0f, true, false, false };    // member only, near
    spots[2] = { 0, 0, 0, 10.0f, true, true, false };    // sees both, nearer than 0
    spots[3] = { 0, 0, 0, 1.0f, false, true, false };    // blind to the member: dropped
    spots[4] = { 0, 0, 0, 2.0f, true, true, true };      // in a hazard: dropped
    spots[5] = { 0, 0, 0, 3.0f, true, false, false };    // member only, nearest
    std::size_t order[6];
    std::size_t const kept = Order(spots, 6, order);
    CHECK(kept == 4);
    CHECK(order[0] == 2);
    CHECK(order[1] == 0);
    CHECK(order[2] == 5);
    CHECK(order[3] == 1);
}

TEST(healer_sight_order_of_nothing_is_empty)
{
    Spot spots[2];
    std::size_t order[2];
    CHECK(Order(spots, 2, order) == 0);
    CHECK(Order(spots, 0, order) == 0);
}

TEST(healer_sight_accepts_only_a_complete_path_that_is_not_a_lap)
{
    CHECK(PathAcceptable(true, 30.0f, 20.0f));
    CHECK(!PathAcceptable(false, 30.0f, 20.0f));
    CHECK(PathAcceptable(true, 80.0f, 20.0f));    // 3 * 20 + 20
    CHECK(!PathAcceptable(true, 81.0f, 20.0f));
    CHECK(!PathAcceptable(true, 95.0f, 60.0f));   // over the cap whatever the straight line
}

TEST(healer_sight_search_rate_limit)
{
    CHECK(MaySearch(0, 100));
    CHECK(!MaySearch(1000, 1000 + SEARCH_GAP_MS - 1));
    CHECK(MaySearch(1000, 1000 + SEARCH_GAP_MS));
    // The clock wraps.
    CHECK(MaySearch(0xFFFFF000u, 0xFFFFF000u + SEARCH_GAP_MS));
}

TEST(healer_sight_log_is_due_every_ten_seconds)
{
    CHECK(LogDue(0, 5));
    CHECK(!LogDue(2000, 11999));
    CHECK(LogDue(2000, 12000));
}

TEST(healer_sight_gives_up_for_twenty_seconds)
{
    CHECK(!GivenUp(0, 500));
    CHECK(GivenUp(1000, 1000));
    CHECK(GivenUp(1000, 1000 + GIVE_UP_MS - 1));
    CHECK(!GivenUp(1000, 1000 + GIVE_UP_MS));
}

TEST(healer_sight_walk_in_flight_holds_the_search_while_moving)
{
    CHECK(WalkInFlight(1000, 2000, true));
    CHECK(!WalkInFlight(1000, 2000, false));
    CHECK(!WalkInFlight(1000, 1000 + WALK_HOLD_MS, true));
    CHECK(!WalkInFlight(0, 2000, true));
}

TEST(healer_sight_state_stops_after_five_steps_for_one_member)
{
    State state;
    for (unsigned i = 0; i < MAX_STEPS_PER_MEMBER; ++i)
        CHECK(state.NoteStep(11));
    CHECK(!state.NoteStep(11));
    // Another member starts the count again; so does seeing him.
    CHECK(state.NoteStep(12));
    state.Seen();
    CHECK(state.steps == 0);
    state.GiveUp(5000);
    CHECK(GivenUp(state.giveUpAtMs, 6000));
    CHECK(!GivenUp(state.giveUpAtMs, 5000 + GIVE_UP_MS));
}

TEST(healer_sight_proof_run_case_steps_for_the_leader_at_37_percent)
{
    // Casterrino (core tier), Otherion at 37 percent 28 to 57 yd away without sight for six seconds.
    Facts group[] = { Member(1, 100, 0, true), Member(2, 37, 6000), Member(3, 100, 0) };
    CHECK(Choose(group, 3, false, false) == 1);
}

TEST(healer_sight_in_a_fight_sight_and_range_both_count)
{
    CHECK(CountsAsUnseen(true, false, false, true));
    CHECK(CountsAsUnseen(true, false, true, false));
    CHECK(!CountsAsUnseen(true, false, true, true));
}

TEST(healer_sight_out_of_a_fight_only_a_fighting_member_out_of_sight_counts)
{
    CHECK(CountsAsUnseen(false, true, false, false));
    CHECK(!CountsAsUnseen(false, false, false, false));  // a hurt member of the group after the pull: the follow walk
    CHECK(!CountsAsUnseen(false, true, true, false));    // in sight but far: the follow walk too
}

TEST(healer_sight_give_up_forgets_the_picked_member)
{
    State state;
    state.pickedGuid = 77;
    state.GiveUp(1000);
    CHECK(state.pickedGuid == 0);
}
