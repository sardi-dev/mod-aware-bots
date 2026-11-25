#include "TestHarness.h"
#include "BreakFollowPolicy.h"

TEST(break_follow_solo_ends_on_group_or_finder)
{
    CHECK(!BreakFollowPolicy::EndSoloBreak(false, false));
    CHECK(BreakFollowPolicy::EndSoloBreak(true, false));
    CHECK(BreakFollowPolicy::EndSoloBreak(false, true));
}

TEST(break_follow_group_ends_when_leader_leaves_range_or_group_changes)
{
    CHECK(!BreakFollowPolicy::EndGroupBreak(true, true, true, 20.0f));
    CHECK(BreakFollowPolicy::EndGroupBreak(true, true, true, 20.1f));
    CHECK(BreakFollowPolicy::EndGroupBreak(true, true, true, 34.2f));
    CHECK(BreakFollowPolicy::EndGroupBreak(false, true, true, 0.0f));
    CHECK(BreakFollowPolicy::EndGroupBreak(true, false, false, 0.0f));
    CHECK(BreakFollowPolicy::EndGroupBreak(true, true, false, 0.0f));
}
