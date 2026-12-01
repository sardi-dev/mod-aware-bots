#include "TestHarness.h"
#include "FollowFallbackPolicy.h"

TEST(follow_fallback_walks_to_the_leader_when_the_formation_move_did_not_start)
{
    // Slave Pens, build 67: the healer 41.4 yd from the leader, standing, the formation move refused.
    FollowFallbackPolicy::State state;
    CHECK(FollowFallbackPolicy::Due(state, false, false, 41.4f, 1000));
}
TEST(follow_fallback_stays_out_when_the_formation_move_started_or_the_bot_walks)
{
    FollowFallbackPolicy::State state;
    CHECK(!FollowFallbackPolicy::Due(state, true, false, 41.4f, 1000));
    CHECK(!FollowFallbackPolicy::Due(state, false, true, 41.4f, 1000));
    CHECK(state.tryAtMs == 0);
}
TEST(follow_fallback_stays_out_inside_the_group)
{
    FollowFallbackPolicy::State state;
    CHECK(!FollowFallbackPolicy::Due(state, false, false, 30.0f, 1000));
    CHECK(FollowFallbackPolicy::Due(state, false, false, 30.5f, 1000));
}
TEST(follow_fallback_asks_once_per_retry_window)
{
    FollowFallbackPolicy::State state;
    CHECK(FollowFallbackPolicy::Due(state, false, false, 41.0f, 5000));
    CHECK(!FollowFallbackPolicy::Due(state, false, false, 41.0f, 5000 + FollowFallbackPolicy::RETRY_MS - 1));
    CHECK(FollowFallbackPolicy::Due(state, false, false, 41.0f, 5000 + FollowFallbackPolicy::RETRY_MS));
}
TEST(follow_fallback_survives_the_clock_wrap)
{
    FollowFallbackPolicy::State state;
    unsigned const before = 0xFFFFFFFFu - 500u;
    CHECK(FollowFallbackPolicy::Due(state, false, false, 41.0f, before));
    CHECK(!FollowFallbackPolicy::Due(state, false, false, 41.0f, before + 1000u));
    CHECK(FollowFallbackPolicy::Due(state, false, false, 41.0f, before + 2500u));
}
TEST(follow_fallback_logs_once_per_gap)
{
    FollowFallbackPolicy::State state;
    CHECK(FollowFallbackPolicy::LogDue(state, 1000));
    CHECK(!FollowFallbackPolicy::LogDue(state, 1000 + FollowFallbackPolicy::LOG_GAP_MS - 1));
    CHECK(FollowFallbackPolicy::LogDue(state, 1000 + FollowFallbackPolicy::LOG_GAP_MS));
}
