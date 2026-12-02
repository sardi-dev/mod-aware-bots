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
