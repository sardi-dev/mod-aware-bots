/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_SPREAD_WEIGHT_POLICY_H
#define AWARE_BOTS_SPREAD_WEIGHT_POLICY_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// Where a random bot is placed (RandomTeleportToLocs) is a draw among destinations that all suit its level, and each
// grid a bot stands in keeps its creatures, navmesh and vmap tiles in memory: about 10 MiB a grid (heaptrack, 2026-12-01:
// 500 bots stood in 242 grids, 196 of them with two bots or fewer). The draw leans mildly toward destinations in a grid
// that other bots already use, so the same number of bots loads fewer grids. It only chooses among equal options: a
// destination in an empty grid keeps a real chance, and a bot in the owner's level band is drawn as before so his zones stay
// as populated as now (owner, 2026-12-01).
namespace SpreadWeight
{
// Bots in a grid at which the bonus is whole; more of them do not weigh more, so a crowded grid does not pull everyone in.
constexpr uint32_t OCCUPANT_CAP = 3;

struct Settings
{
    bool enabled = true;
    double occupiedBonus = 1.0;     // the weight of a grid holding OCCUPANT_CAP bots is 1 + this; an empty grid weighs 1
    uint32_t protectMinLevel = 55;  // a bot of these levels is drawn uniformly
    uint32_t protectMaxLevel = 65;
};

inline bool Applies(Settings const& settings, uint32_t botLevel, bool cityDraw)
{
    if (!settings.enabled || settings.occupiedBonus <= 0.0 || cityDraw)
        return false;

    return botLevel < settings.protectMinLevel || botLevel > settings.protectMaxLevel;
}

inline double Weight(Settings const& settings, uint32_t occupants)
{
    uint32_t const counted = std::min(occupants, OCCUPANT_CAP);
    return 1.0 + settings.occupiedBonus * double(counted) / double(OCCUPANT_CAP);
}

// The order in which to try the destinations: a weighted random permutation (each draw takes a destination with a chance in
// proportion to its weight). `uniforms` holds one number in (0, 1] per destination; the caller draws them, so the order is
// the same for the same numbers. A weight of 1 for every destination is a uniform shuffle.
inline std::vector<std::size_t> Order(std::vector<double> const& weights, std::vector<double> const& uniforms)
{
    std::size_t const count = std::min(weights.size(), uniforms.size());
    std::vector<double> key(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        double const u = std::min(1.0, std::max(uniforms[i], 1e-12));
        double const w = weights[i] > 0.0 ? weights[i] : 1e-12;
        key[i] = -std::log(u) / w;
    }

    std::vector<std::size_t> order(count);
    for (std::size_t i = 0; i < count; ++i)
        order[i] = i;

    std::stable_sort(order.begin(), order.end(), [&key](std::size_t a, std::size_t b) { return key[a] < key[b]; });
    return order;
}
}  // namespace SpreadWeight

#endif
