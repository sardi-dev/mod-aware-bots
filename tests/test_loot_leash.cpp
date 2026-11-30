#include "TestHarness.h"
#include "LootLeashPolicy.h"

TEST(loot_leash_does_not_apply_outside_a_led_dungeon)
{
    CHECK(LootLeashPolicy::MayWalkToLoot(false, 40.0f, 90.0f));
    CHECK(LootLeashPolicy::MayWalkToLoot(false, 14.0f, 5.0f));
}
TEST(loot_leash_walks_to_a_near_corpse_beside_the_leader)
{
    CHECK(LootLeashPolicy::MayWalkToLoot(true, 14.0f, 8.0f));
    CHECK(LootLeashPolicy::MayWalkToLoot(true, 14.0f, 30.0f));
}
TEST(loot_leash_drops_a_stale_target_the_group_walked_away_from)
{
    // Slave Pens +5:11: the healer and the mage 40 yd from a corpse, 83 yd from the leader.
    CHECK(!LootLeashPolicy::MayWalkToLoot(true, 40.4f, 83.0f));
    // the corpse alone is too far even with the leader in reach
    CHECK(!LootLeashPolicy::MayWalkToLoot(true, 26.0f, 10.0f));
    CHECK(LootLeashPolicy::MayWalkToLoot(true, 25.0f, 10.0f));
}
TEST(loot_leash_a_straggler_follows_instead_of_looting)
{
    CHECK(!LootLeashPolicy::MayWalkToLoot(true, 12.0f, 30.5f));
    CHECK(LootLeashPolicy::MayWalkToLoot(true, 12.0f, 30.0f));
    CHECK(!LootLeashPolicy::MayWalkToLoot(true, 12.0f, 107.0f));
}
TEST(loot_leash_a_corpse_in_hand_reach_is_always_taken)
{
    CHECK(LootLeashPolicy::MayWalkToLoot(true, 6.0f, 107.0f));
    CHECK(LootLeashPolicy::MayWalkToLoot(true, 3.0f, 60.0f));
    CHECK(!LootLeashPolicy::MayWalkToLoot(true, 6.5f, 60.0f));
}
TEST(loot_leash_uses_the_follow_gap_distance)
{
    CHECK(LootLeashPolicy::LEADER_LEASH_YARDS == FollowGapPolicy::FAR_YARDS);
}
