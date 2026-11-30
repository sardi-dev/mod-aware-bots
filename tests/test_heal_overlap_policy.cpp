#include "TestHarness.h"
#include "HealOverlapPolicy.h"

namespace
{
constexpr std::uint32_t CRITICAL = 20;
constexpr std::uint32_t MEDIUM = 65;

// What the heal target value decided before the policy: a member under the medium threshold was always a candidate.
constexpr bool OldRule(bool raid, std::uint32_t health, bool beingHealed)
{
    return raid || health < MEDIUM || !beingHealed;
}
}

TEST(heal_overlap_a_member_nobody_heals_is_a_candidate)
{
    CHECK(HealOverlapPolicy::IsCandidate(false, 30, CRITICAL, false));
    CHECK(HealOverlapPolicy::IsCandidate(false, 90, CRITICAL, false));
}
// 09:01:33 in the Slave Pens run: the healer at 35 percent, the tank's Flash of Light already on its way.
TEST(heal_overlap_second_healer_leaves_a_member_whose_heal_is_on_its_way)
{
    CHECK(!HealOverlapPolicy::IsCandidate(false, 35, CRITICAL, true));
    CHECK(!HealOverlapPolicy::IsCandidate(false, 64, CRITICAL, true));
    CHECK(!HealOverlapPolicy::IsCandidate(false, 90, CRITICAL, true));
}
TEST(heal_overlap_a_member_about_to_die_may_be_healed_twice)
{
    CHECK(HealOverlapPolicy::IsCandidate(false, 19, CRITICAL, true));
    CHECK(HealOverlapPolicy::IsCandidate(false, 1, CRITICAL, true));
    CHECK(!HealOverlapPolicy::IsCandidate(false, 20, CRITICAL, true));
}
TEST(heal_overlap_raid_groups_keep_overlapping)
{
    CHECK(HealOverlapPolicy::IsCandidate(true, 40, CRITICAL, true));
    CHECK(HealOverlapPolicy::IsCandidate(true, 95, CRITICAL, true));
}
// Regression guard: from the medium threshold up the rule is the old one.
TEST(heal_overlap_matches_the_old_rule_from_the_medium_threshold_up)
{
    for (int raid = 0; raid <= 1; ++raid)
        for (std::uint32_t health = MEDIUM; health <= 100; ++health)
            for (int healed = 0; healed <= 1; ++healed)
                CHECK(HealOverlapPolicy::IsCandidate(raid, health, CRITICAL, healed) == OldRule(raid, health, healed));
}
// Under the medium threshold the new rule is never more permissive than the old one.
TEST(heal_overlap_is_never_more_permissive_than_before)
{
    for (int raid = 0; raid <= 1; ++raid)
        for (std::uint32_t health = 0; health <= 100; ++health)
            for (int healed = 0; healed <= 1; ++healed)
                CHECK(!HealOverlapPolicy::IsCandidate(raid, health, CRITICAL, healed) || OldRule(raid, health, healed));
}
TEST(heal_overlap_check_skips_full_health_and_raids)
{
    CHECK(HealOverlapPolicy::NeedsOverlapCheck(false, 99));
    CHECK(!HealOverlapPolicy::NeedsOverlapCheck(false, 100));
    CHECK(!HealOverlapPolicy::NeedsOverlapCheck(true, 50));
}
