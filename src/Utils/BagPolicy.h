/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#ifndef MOD_AWARE_BOTS_BAG_POLICY_H
#define MOD_AWARE_BOTS_BAG_POLICY_H

#include <cstdint>

// Bags-first buying (gear realism WP2, BT-971): a bag is bought before gear, after the repair, training and travel
// reserves (the "free money for gear" budget already subtracts them). Only on trips the bot already makes. Pure
// rules here; BotShopping::BuyBagAt reads the four bag slots into sizes (0 for an empty slot) and asks.
namespace BagPolicy
{
constexpr uint32_t BAG_SLOTS = 4;
constexpr uint32_t BACKPACK_SLOTS = 16;

struct State
{
    uint32_t equipped = 0;      // filled bag slots, 0..4
    uint32_t emptySlots = 0;    // BAG_SLOTS - equipped
    uint32_t smallestSlots = 0; // smallest equipped bag size, 0 while a slot is empty
    uint32_t totalSlots = 0;    // backpack plus equipped bag sizes
};

inline State StateOf(uint32_t const bagSizes[BAG_SLOTS])
{
    State state;
    state.totalSlots = BACKPACK_SLOTS;
    uint32_t smallest = 0;
    for (uint32_t i = 0; i < BAG_SLOTS; ++i)
    {
        if (!bagSizes[i])
            continue;
        ++state.equipped;
        state.totalSlots += bagSizes[i];
        if (!smallest || bagSizes[i] < smallest)
            smallest = bagSizes[i];
    }
    state.emptySlots = BAG_SLOTS - state.equipped;
    state.smallestSlots = state.emptySlots ? 0 : smallest;
    return state;
}

// How many bags a bot aims to carry (owner 2026-12-11: 2 already below 20, third at 30, fourth at 40).
constexpr uint32_t TargetBagCount(uint32_t level)
{
    return level < 30 ? 2 : (level < 40 ? 3 : 4);
}

// Fill an empty slot only below the level target; with all slots full, replace the smallest with a strictly bigger bag.
inline bool WorthBuying(uint32_t containerSlots, State const& state, uint32_t level)
{
    if (!containerSlots)
        return false;
    if (state.emptySlots)
        return state.equipped < TargetBagCount(level);
    return containerSlots > state.smallestSlots;
}

// The slot a bought bag goes to: the first empty slot, else the smallest bag's slot (ties keep the lowest index).
inline uint32_t DestinationSlot(uint32_t const bagSizes[BAG_SLOTS])
{
    uint32_t smallest = 0;
    for (uint32_t i = 0; i < BAG_SLOTS; ++i)
    {
        if (!bagSizes[i])
            return i;
        if (i == 0 || bagSizes[i] < bagSizes[smallest])
            smallest = i;
    }
    return smallest;
}
}

#endif
