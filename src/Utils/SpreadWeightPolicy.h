/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_SPREAD_WEIGHT_POLICY_H
#define AWARE_BOTS_SPREAD_WEIGHT_POLICY_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

// Where a random bot is placed (RandomTeleportToLocs) is a draw among destinations that all suit its level, and each
// grid a bot stands in keeps its creatures, navmesh and vmap tiles in memory: about 10 MiB a grid (heaptrack, 2026-12-01:
// 500 bots stood in 242 grids, 196 of them with two bots or fewer). The draw leans mildly toward destinations in a grid
// that other bots already use, so the same number of bots loads fewer grids. It only chooses among equal options: a
// destination in an empty grid keeps a real chance, and a bot in the owner's level band is drawn as before so his zones stay
// as populated as now (owner, 2026-12-01).
//
// BT-824 (ADR 0036) carries the same lean to the choosers that run all the time and not only at placement: the grind and camp
// spots of the rpg travel and the zone a flight goes to. They draw one destination, not an order, so PickIndex takes the
// weights and one number. A bot of a level an online human is near (the human's level, plus or minus
// protectHumanLevels) is drawn as before, so the zones the owner plays never empty out. The grid and zone counts come from
// one Census the module rebuilds every few seconds, so a pick costs a lookup per candidate and nothing per tick.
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
    bool travelEnabled = false;         // BT-824: grind, camp and flight picks (off: they are drawn as before)
    double travelBonus = 0.5;           // the same bonus for those picks; milder than a placement, they run all the time
    uint32_t protectHumanLevels = 0;    // levels either side of an online human's level drawn as before; 0 = not looked at
};

// True when [low, high] is within `range` levels of a level in `humanLevels`. Off (false) when range is 0.
inline bool NearHumanLevel(std::vector<uint32_t> const& humanLevels, uint32_t range, uint32_t low, uint32_t high)
{
    if (range == 0)
        return false;

    for (uint32_t const level : humanLevels)
        if (uint64_t(level) + range >= low && level <= uint64_t(high) + range)
            return true;

    return false;
}

// True when [low, high] overlaps the configured owner band.
inline bool InProtectedBand(Settings const& settings, uint32_t low, uint32_t high)
{
    return low <= settings.protectMaxLevel && high >= settings.protectMinLevel;
}

inline bool Applies(Settings const& settings, uint32_t botLevel, bool cityDraw)
{
    if (!settings.enabled || settings.occupiedBonus <= 0.0 || cityDraw)
        return false;

    return botLevel < settings.protectMinLevel || botLevel > settings.protectMaxLevel;
}

// Placement (RandomTeleportToLocs) with the online humans taken into account.
inline bool Applies(Settings const& settings, uint32_t botLevel, bool cityDraw, std::vector<uint32_t> const& humanLevels)
{
    return Applies(settings, botLevel, cityDraw) &&
           !NearHumanLevel(humanLevels, settings.protectHumanLevels, botLevel, botLevel);
}

// The weight of a destination for a travel pick, the same shape as Weight with the travel bonus.
inline double TravelWeight(Settings const& settings, uint32_t occupants)
{
    uint32_t const counted = std::min(occupants, OCCUPANT_CAP);
    return 1.0 + settings.travelBonus * double(counted) / double(OCCUPANT_CAP);
}

// A travel pick (grind, camp or flight zone) for destinations that suit levels [low, high]: weighted only when the switch is
// on, the draw is not a city draw, and neither the owner band nor an online human's level is covered.
inline bool TravelApplies(Settings const& settings, bool cityDraw, uint32_t low, uint32_t high,
                          std::vector<uint32_t> const& humanLevels)
{
    if (!settings.travelEnabled || settings.travelBonus <= 0.0 || cityDraw)
        return false;

    return !InProtectedBand(settings, low, high) && !NearHumanLevel(humanLevels, settings.protectHumanLevels, low, high);
}

// Give each protected candidate the unprotected mean weight, preserving its uniform share of the whole draw.
inline std::vector<double> PreserveProtectedShare(std::vector<double> weights, std::vector<bool> const& protectedCandidates)
{
    if (weights.size() != protectedCandidates.size())
        return weights;

    double unprotectedTotal = 0.0;
    std::size_t unprotectedCount = 0;
    for (std::size_t i = 0; i < weights.size(); ++i)
    {
        if (!protectedCandidates[i])
        {
            unprotectedTotal += weights[i];
            ++unprotectedCount;
        }
    }

    if (unprotectedCount == 0)
        return weights;

    double const mean = unprotectedTotal / double(unprotectedCount);
    for (std::size_t i = 0; i < weights.size(); ++i)
        if (protectedCandidates[i])
            weights[i] = mean;

    return weights;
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

// One destination by weight: `unit` in [0, 1) picks the point on the line of the summed weights. Weights of 0 or less count as
// 0; if none is positive the first destination is returned. npos for an empty list.
constexpr std::size_t NO_PICK = static_cast<std::size_t>(-1);

inline std::size_t PickIndex(std::vector<double> const& weights, double unit)
{
    if (weights.empty())
        return NO_PICK;

    double total = 0.0;
    for (double const w : weights)
        total += w > 0.0 ? w : 0.0;
    if (total <= 0.0)
        return 0;

    double const target = std::min(std::max(unit, 0.0), 1.0) * total;
    double accumulated = 0.0;
    for (std::size_t i = 0; i < weights.size(); ++i)
    {
        accumulated += weights[i] > 0.0 ? weights[i] : 0.0;
        if (target < accumulated)
            return i;
    }
    return weights.size() - 1;
}

inline uint64_t GridKey(uint32_t mapId, uint32_t gridX, uint32_t gridY)
{
    return (uint64_t(mapId) << 32) | (uint64_t(gridX & 0xFFFFu) << 16) | uint64_t(gridY & 0xFFFFu);
}

// How many players stand in each grid and zone, and the levels of the humans online. Built by the module on the world thread
// every few seconds, then only read (from the map threads too), so it holds no lock.
class Census
{
public:
    void AddPlayer(uint64_t gridKey, uint32_t zoneId)
    {
        ++_grids[gridKey];
        ++_zones[zoneId];
    }

    void AddHuman(uint32_t level) { _humanLevels.push_back(level); }

    uint32_t InGrid(uint64_t gridKey) const
    {
        auto const found = _grids.find(gridKey);
        return found != _grids.end() ? found->second : 0;
    }

    uint32_t InZone(uint32_t zoneId) const
    {
        auto const found = _zones.find(zoneId);
        return found != _zones.end() ? found->second : 0;
    }

    std::vector<uint32_t> const& HumanLevels() const { return _humanLevels; }

private:
    std::unordered_map<uint64_t, uint32_t> _grids;
    std::unordered_map<uint32_t, uint32_t> _zones;
    std::vector<uint32_t> _humanLevels;
};

// The count a bot sees for the place it stands in: the census holds the bot itself, and its own presence must not pull it to
// stay where it is.
inline uint32_t OthersHere(uint32_t counted, bool botStandsHere)
{
    return (botStandsHere && counted > 0) ? counted - 1 : counted;
}

// The census is rebuilt when it is older than the interval (the unsigned difference survives the millisecond clock wrapping).
inline bool RefreshDue(bool built, uint32_t nowMs, uint32_t builtMs, uint32_t intervalMs)
{
    return !built || uint32_t(nowMs - builtMs) >= intervalMs;
}
}  // namespace SpreadWeight

#endif
