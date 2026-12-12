/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "BagPolicy.h"
#include "TestHarness.h"

using namespace BagPolicy;

TEST(bag_policy_target_count_grows_with_level)
{
    // Owner 2026-12-11: 2 below 20 already, third at 30, fourth at 40.
    CHECK(TargetBagCount(1) == 2);
    CHECK(TargetBagCount(19) == 2);
    CHECK(TargetBagCount(20) == 2);
    CHECK(TargetBagCount(29) == 2);
    CHECK(TargetBagCount(30) == 3);
    CHECK(TargetBagCount(39) == 3);
    CHECK(TargetBagCount(40) == 4);
    CHECK(TargetBagCount(90) == 4);
}

TEST(bag_policy_state_counts_equipped_and_smallest)
{
    uint32_t const sizes[BAG_SLOTS] = { 6, 0, 8, 0 };
    State const state = StateOf(sizes);
    CHECK(state.equipped == 2);
    CHECK(state.emptySlots == 2);
    CHECK(state.smallestSlots == 0);
    CHECK(state.totalSlots == 30);

    uint32_t const full[BAG_SLOTS] = { 6, 8, 6, 12 };
    State const fullState = StateOf(full);
    CHECK(fullState.equipped == 4);
    CHECK(fullState.emptySlots == 0);
    CHECK(fullState.smallestSlots == 6);
    CHECK(fullState.totalSlots == 48);
}

TEST(bag_policy_fills_only_below_the_target)
{
    uint32_t const one[BAG_SLOTS] = { 6, 0, 0, 0 };
    CHECK(WorthBuying(6, StateOf(one), 10));   // one of the two wanted below 20
    uint32_t const two[BAG_SLOTS] = { 6, 6, 0, 0 };
    CHECK(!WorthBuying(12, StateOf(two), 10)); // at the target: an empty slot stays empty
    CHECK(WorthBuying(12, StateOf(two), 35));  // but a level 35 bot wants the third
    CHECK(!WorthBuying(0, StateOf(one), 10));
}

TEST(bag_policy_replaces_only_with_a_bigger_bag)
{
    uint32_t const full[BAG_SLOTS] = { 6, 8, 6, 12 };
    State const state = StateOf(full);
    CHECK(WorthBuying(8, state, 38));
    CHECK(!WorthBuying(6, state, 38));
    CHECK(!WorthBuying(4, state, 38));
}

TEST(bag_policy_destination_is_first_empty_else_smallest)
{
    uint32_t const withEmpty[BAG_SLOTS] = { 6, 0, 8, 6 };
    CHECK(DestinationSlot(withEmpty) == 1);
    uint32_t const full[BAG_SLOTS] = { 8, 6, 12, 6 };
    CHECK(DestinationSlot(full) == 1);
    uint32_t const ties[BAG_SLOTS] = { 6, 6, 6, 6 };
    CHECK(DestinationSlot(ties) == 0);
}
