#include "TestHarness.h"
#include "MopTjsState.h"

using namespace MopTjsState;

TEST(mop_tjs_state_an_add_is_marked_for_twenty_seconds)
{
    State state;
    MarkAdd(state, 77, 1000);
    CHECK(AddMarked(state, 77, 1000 + ADD_HOLD_MS - 1));
    CHECK(!AddMarked(state, 77, 1000 + ADD_HOLD_MS));
    CHECK(!AddMarked(state, 78, 2000));
}
TEST(mop_tjs_state_marking_the_same_add_again_reuses_its_slot)
{
    State state;
    MarkAdd(state, 77, 1000);
    MarkAdd(state, 77, 5000);
    int used = 0;
    for (size_t i = 0; i < ADD_SLOTS; ++i)
        used += state.addAtMs[i] != 0;
    CHECK(used == 1);
    CHECK(AddMarked(state, 77, 5000 + ADD_HOLD_MS - 1));
}
TEST(mop_tjs_state_a_full_table_drops_an_expired_add_first_then_the_oldest)
{
    State state;
    for (size_t i = 0; i < ADD_SLOTS; ++i)
        MarkAdd(state, 100 + i, 1000 + uint32_t(i) * 10);
    // All still held: the oldest (100) goes.
    MarkAdd(state, 200, 2000);
    CHECK(AddMarked(state, 200, 2000));
    CHECK(!AddMarked(state, 100, 2000));
    CHECK(AddMarked(state, 101, 2000));
    // Later the rest have expired: a new add takes an expired slot, not a live one.
    MarkAdd(state, 300, 1000 + ADD_HOLD_MS + 500);
    CHECK(AddMarked(state, 300, 1000 + ADD_HOLD_MS + 500));
    CHECK(AddMarked(state, 200, 1000 + ADD_HOLD_MS + 500));
}
TEST(mop_tjs_state_the_clock_wrap_does_not_free_a_mark)
{
    State state;
    MarkAdd(state, 5, 0xFFFFFF00u);
    CHECK(AddMarked(state, 5, 100u));
    CHECK(!AddMarked(state, 5, 0xFFFFFF00u + ADD_HOLD_MS));
}
TEST(mop_tjs_state_a_state_line_is_due_once_per_gap)
{
    State state;
    CHECK(NoteDue(state, 5000));
    CHECK(!NoteDue(state, 5000 + NOTE_GAP_MS - 1));
    CHECK(NoteDue(state, 5000 + NOTE_GAP_MS));
}
TEST(mop_tjs_state_a_refused_walk_backs_off_for_a_second)
{
    State state;
    CHECK(!WalkBackedOff(state, 3000));
    WalkRefused(state, 3000);
    CHECK(WalkBackedOff(state, 3000));
    CHECK(WalkBackedOff(state, 3000 + WALK_BACKOFF_MS - 1));
    CHECK(!WalkBackedOff(state, 3000 + WALK_BACKOFF_MS));
}
TEST(mop_tjs_state_each_bot_has_its_own_state)
{
    State a, b;
    MarkAdd(a, 9, 1000);
    CHECK(AddMarked(a, 9, 1500));
    CHECK(!AddMarked(b, 9, 1500));
}

TEST(mop_tjs_state_a_walk_that_brings_no_progress_for_three_seconds_is_stalled)
{
    State state;
    CHECK(!ApproachStalled(state, 9, 21.0f, 10000));                           // the record starts
    CHECK(!ApproachStalled(state, 9, 21.0f, 10000 + APPROACH_STALL_MS - 1));
    CHECK(ApproachStalled(state, 9, 20.5f, 10000 + APPROACH_STALL_MS));       // 0.5 yd is not progress
    CHECK(ApproachStalled(state, 9, 21.4f, 10000 + 2 * APPROACH_STALL_MS));
}
TEST(mop_tjs_state_progress_restarts_the_stall_window)
{
    State state;
    ApproachStalled(state, 9, 21.0f, 10000);
    CHECK(!ApproachStalled(state, 9, 21.0f - APPROACH_PROGRESS_YARDS - 0.1f, 12000));
    CHECK(!ApproachStalled(state, 9, 19.0f, 12000 + APPROACH_STALL_MS - 1));
    CHECK(ApproachStalled(state, 9, 19.0f, 12000 + APPROACH_STALL_MS));
}
TEST(mop_tjs_state_a_different_add_starts_a_new_record)
{
    State state;
    ApproachStalled(state, 9, 21.0f, 10000);
    CHECK(!ApproachStalled(state, 10, 21.0f, 10000 + 2 * APPROACH_STALL_MS));
    CHECK(state.approach.guid == 10);
    CHECK(state.approach.hops == 0);
}
TEST(mop_tjs_state_a_hop_counts_and_waits_a_full_window)
{
    State state;
    ApproachStalled(state, 9, 21.0f, 10000);
    CHECK(ApproachStalled(state, 9, 21.0f, 10000 + APPROACH_STALL_MS));
    ApproachHopped(state, 0, 21.0f, 14000);
    CHECK(state.approach.hops == 1);
    ApproachHopped(state, 2, 21.0f, 14000);   // two stages skipped as too short
    CHECK(state.approach.hops == 3);
    ApproachHopped(state, 0, 21.0f, 14000);
    CHECK(!ApproachStalled(state, 9, 21.0f, 14000 + APPROACH_STALL_MS - 1));
    CHECK(ApproachStalled(state, 9, 21.0f, 14000 + APPROACH_STALL_MS));
}
TEST(mop_tjs_state_an_ended_record_starts_over_and_counts_the_wait)
{
    State state;
    ApproachStalled(state, 9, 21.0f, 10000);
    CHECK(ApproachAgeMs(state, 9, 16000) == 6000);
    CHECK(ApproachAgeMs(state, 10, 16000) == 0);
    ApproachEnded(state);
    CHECK(ApproachAgeMs(state, 9, 16000) == 0);
    CHECK(state.approach.hops == 0);
}
TEST(mop_tjs_state_the_clock_wrap_does_not_hide_a_stall)
{
    State state;
    ApproachStalled(state, 9, 21.0f, 0xFFFFFF00u);
    CHECK(ApproachStalled(state, 9, 21.0f, 0xFFFFFF00u + APPROACH_STALL_MS));
}

TEST(mop_tjs_state_hops_used_on_an_add_survive_a_switch_to_another_add_and_back)
{
    State state;
    ApproachStalled(state, 9, 30.0f, 10000);
    ApproachHopped(state, 0, 30.0f, 10000);
    ApproachHopped(state, 1, 25.0f, 14000);
    CHECK(state.approach.hops == 2);
    ApproachStalled(state, 10, 15.0f, 20000);          // the pick moves to another add
    CHECK(state.approach.hops == 0);
    ApproachStalled(state, 9, 30.0f, 30000);           // and back within the memory
    CHECK(state.approach.hops == 2);
}
TEST(mop_tjs_state_the_memory_of_hops_runs_out)
{
    State state;
    ApproachStalled(state, 9, 30.0f, 10000);
    ApproachHopped(state, 0, 30.0f, 10000);
    ApproachEnded(state);
    ApproachStalled(state, 9, 30.0f, 10000 + HOP_MEMORY_MS - 1);
    CHECK(state.approach.hops == 1);
    ApproachEnded(state);
    ApproachStalled(state, 9, 30.0f, 10000 + HOP_MEMORY_MS);
    CHECK(state.approach.hops == 0);
}
TEST(mop_tjs_state_the_hop_table_reuses_an_add_slot_and_drops_the_oldest_when_full)
{
    State state;
    for (size_t i = 0; i < ADD_SLOTS; ++i)
        RememberHops(state, 100 + i, 1, 1000 + uint32_t(i) * 10);
    RememberHops(state, 100 + 3, 3, 2000);              // same add: its own slot
    CHECK(HopsRemembered(state, 103, 2000) == 3);
    RememberHops(state, 500, 2, 2100);                  // full and all fresh: the oldest (100) goes
    CHECK(HopsRemembered(state, 500, 2100) == 2);
    CHECK(HopsRemembered(state, 100, 2100) == 0);
    CHECK(HopsRemembered(state, 101, 2100) == 1);
}
