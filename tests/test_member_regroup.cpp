#include "TestHarness.h"
#include "MemberRegroupPolicy.h"

TEST(member_regroup_clock_starts_keeps_and_resets)
{
    CHECK(MemberRegroupPolicy::NextSince(true, 0, 100) == 100);
    CHECK(MemberRegroupPolicy::NextSince(true, 100, 130) == 100);
    CHECK(MemberRegroupPolicy::NextSince(false, 100, 130) == 0);
}
TEST(member_regroup_walks_after_fifteen_seconds_for_thirty)
{
    // Deadmines run 5: the damage dealers stood by the leader 4 min while the watcher was out of their sight.
    CHECK(!MemberRegroupPolicy::ShouldWalk(0, 1000, false, true, 30.0f, 10.0f));
    CHECK(!MemberRegroupPolicy::ShouldWalk(1000, 1014, false, true, 30.0f, 10.0f));
    CHECK(MemberRegroupPolicy::ShouldWalk(1000, 1015, false, true, 30.0f, 10.0f));
    CHECK(MemberRegroupPolicy::ShouldWalk(1000, 1044, false, true, 30.0f, 10.0f));
    CHECK(!MemberRegroupPolicy::ShouldWalk(1000, 1045, false, true, 30.0f, 10.0f));
}
TEST(member_regroup_never_ahead_of_the_tank)
{
    CHECK(!MemberRegroupPolicy::ShouldWalk(1000, 1020, false, true, 12.0f, 10.0f));
    CHECK(MemberRegroupPolicy::ShouldWalk(1000, 1020, false, true, 12.1f, 10.0f));
    CHECK(!MemberRegroupPolicy::ShouldWalk(1000, 1020, false, true, 5.0f, 10.0f));
}

TEST(member_regroup_urgent_fight_walks_after_two_seconds)
{
    CHECK(MemberRegroupPolicy::Urgent(true, 1));
    CHECK(MemberRegroupPolicy::Urgent(false, 3));
    CHECK(!MemberRegroupPolicy::Urgent(false, 2));
    CHECK(!MemberRegroupPolicy::ShouldWalk(1000, 1001, true, true, 30.0f, 10.0f));
    CHECK(MemberRegroupPolicy::ShouldWalk(1000, 1002, true, true, 30.0f, 10.0f));
    CHECK(!MemberRegroupPolicy::ShouldWalk(1000, 1032, true, true, 30.0f, 10.0f));
}
TEST(member_regroup_without_a_tank)
{
    CHECK(MemberRegroupPolicy::ShouldWalk(1000, 1002, true, false, 5.0f, 10.0f));
    CHECK(MemberRegroupPolicy::SafeFromAttacker(false, 1.0f, 10.0f));
}
TEST(member_regroup_visible_other_attacker_does_not_hide_the_fight)
{
    CHECK(!MemberRegroupPolicy::ConsiderAttacker(false, true));
    CHECK(MemberRegroupPolicy::ConsiderAttacker(false, false));
    CHECK(!MemberRegroupPolicy::ConsiderAttacker(true, false));
}
