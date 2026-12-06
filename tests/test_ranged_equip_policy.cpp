#include "TestHarness.h"
#include "RangedEquipPolicy.h"

// Owner's 2026-12-06 screenshots: a level 31 hunter kept a level 1 bow with four better ones in its bags.
TEST(ranged_equip_fills_an_empty_main_hand)
{
    CHECK(RangedEquipPolicy::ShouldReplaceMainHand(false, 10.0f, 0.0f, 0.0f, 0.0f));
    CHECK(RangedEquipPolicy::ShouldReplaceMainHand(false, 0.0f, 0.0f, 0.0f, 0.0f));
}

TEST(ranged_equip_replaces_a_weaker_main_hand)
{
    CHECK(RangedEquipPolicy::ShouldReplaceMainHand(true, 31.0f, 2.0f, 0.0f, 0.0f));
}

TEST(ranged_equip_keeps_an_equal_or_better_main_hand)
{
    CHECK(!RangedEquipPolicy::ShouldReplaceMainHand(true, 22.0f, 31.0f, 9.0f, 3.0f));
    CHECK(!RangedEquipPolicy::ShouldReplaceMainHand(true, 31.0f, 31.0f, 9.0f, 3.0f));
}

// The "item upgrade" value accepts a weapon when neither scores and it deals more damage; the equip step must agree.
TEST(ranged_equip_without_scores_compares_damage)
{
    CHECK(RangedEquipPolicy::ShouldReplaceMainHand(true, 0.0f, 0.0f, 9.0f, 3.0f));
    CHECK(!RangedEquipPolicy::ShouldReplaceMainHand(true, 0.0f, 0.0f, 3.0f, 3.0f));
}
