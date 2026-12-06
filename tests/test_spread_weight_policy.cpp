/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "SpreadWeightPolicy.h"

#include <cstdint>
#include <random>
#include <set>
#include <vector>

using namespace SpreadWeight;

TEST(spread_weight_bots_in_the_owner_band_are_drawn_uniformly)
{
    Settings settings;
    CHECK(!Applies(settings, 55, false));
    CHECK(!Applies(settings, 60, false));
    CHECK(!Applies(settings, 65, false));
    CHECK(Applies(settings, 54, false));
    CHECK(Applies(settings, 66, false));
    CHECK(Applies(settings, 20, false));
}

TEST(spread_weight_switch_zero_bonus_and_city_draws_leave_the_draw_alone)
{
    Settings settings;
    settings.enabled = false;
    CHECK(!Applies(settings, 20, false));

    settings = Settings();
    settings.occupiedBonus = 0.0;
    CHECK(!Applies(settings, 20, false));

    settings = Settings();
    CHECK(!Applies(settings, 20, true));
}

TEST(spread_weight_grows_with_the_bots_present_up_to_the_cap)
{
    Settings settings;
    CHECK_NEAR(Weight(settings, 0), 1.0, 1e-9);
    CHECK_NEAR(Weight(settings, 1), 1.0 + 1.0 / 3.0, 1e-9);
    CHECK_NEAR(Weight(settings, 3), 2.0, 1e-9);
    CHECK_NEAR(Weight(settings, 40), 2.0, 1e-9);

    settings.occupiedBonus = 0.5;
    CHECK_NEAR(Weight(settings, 3), 1.5, 1e-9);
}

TEST(spread_weight_order_is_a_permutation_and_follows_the_numbers)
{
    std::vector<double> const weights = {1.0, 1.0, 1.0};
    // equal weights: the smallest -ln(u) first, that is the largest u
    std::vector<std::size_t> const order = Order(weights, {0.2, 0.9, 0.5});
    CHECK(order.size() == 3);
    CHECK(order[0] == 1);
    CHECK(order[1] == 2);
    CHECK(order[2] == 0);
}

TEST(spread_weight_a_heavier_destination_moves_forward_for_the_same_number)
{
    // u = 0.5 for both: the heavier one has the smaller key
    std::vector<std::size_t> const order = Order({1.0, 2.0}, {0.5, 0.5});
    CHECK(order[0] == 1);
}

TEST(spread_weight_empty_input_gives_an_empty_order)
{
    CHECK(Order({}, {}).empty());
}

TEST(spread_weight_first_choice_follows_the_weights)
{
    // Many draws: a weight 2 destination comes first about twice as often as a weight 1 destination, and the weight 1
    // destination still comes first in about a third of the draws, so an empty grid keeps a real chance.
    std::mt19937 rnd(12345);
    std::uniform_real_distribution<double> unit(1e-9, 1.0);
    uint32_t first[3] = {0, 0, 0};
    std::vector<double> const weights = {1.0, 1.0, 2.0};
    uint32_t const draws = 40000;
    for (uint32_t d = 0; d < draws; ++d)
    {
        std::vector<double> u = {unit(rnd), unit(rnd), unit(rnd)};
        ++first[Order(weights, u)[0]];
    }

    CHECK_NEAR(double(first[0]) / draws, 0.25, 0.02);
    CHECK_NEAR(double(first[1]) / draws, 0.25, 0.02);
    CHECK_NEAR(double(first[2]) / draws, 0.50, 0.02);
}

TEST(spread_weight_placements_load_fewer_distinct_grids)
{
    // 60 bots of one bracket draw among 30 destinations in 30 grids, one after the other; every placement makes its grid
    // occupied. The mean number of distinct grids used must fall with the bonus.
    auto distinctGrids = [](double bonus, uint32_t seed)
    {
        Settings settings;
        settings.occupiedBonus = bonus;
        std::mt19937 rnd(seed);
        std::uniform_real_distribution<double> unit(1e-9, 1.0);
        std::vector<uint32_t> occupants(30, 0);
        for (uint32_t bot = 0; bot < 60; ++bot)
        {
            std::vector<double> weights(30), u(30);
            for (std::size_t i = 0; i < 30; ++i)
            {
                weights[i] = Weight(settings, occupants[i]);
                u[i] = unit(rnd);
            }
            ++occupants[Order(weights, u)[0]];
        }

        uint32_t used = 0;
        for (uint32_t n : occupants)
            used += n ? 1 : 0;
        return used;
    };

    double plain = 0, weighted = 0;
    uint32_t const runs = 300;
    for (uint32_t run = 0; run < runs; ++run)
    {
        plain += distinctGrids(0.0, 1000 + run);
        weighted += distinctGrids(1.0, 1000 + run);
    }

    CHECK(weighted < plain);
    CHECK(weighted / runs > 15.0);  // mild: the bots still use well over half of the grids
}

// BT-824: the travel picks (grind, camp, flight zone)

TEST(spread_weight_human_band_is_off_at_range_zero_and_covers_the_range_either_side)
{
    std::vector<uint32_t> const humans = {90};
    CHECK(!NearHumanLevel(humans, 0, 90, 90));
    CHECK(NearHumanLevel(humans, 5, 90, 90));
    CHECK(NearHumanLevel(humans, 5, 85, 85));
    CHECK(NearHumanLevel(humans, 5, 95, 95));
    CHECK(!NearHumanLevel(humans, 5, 84, 84));
    CHECK(!NearHumanLevel(humans, 5, 96, 96));
    // a bracket counts when any of its levels is within range
    CHECK(NearHumanLevel(humans, 5, 60, 85));
    CHECK(!NearHumanLevel(humans, 5, 60, 84));
    CHECK(!NearHumanLevel({}, 5, 1, 90));
    // a low human level must not wrap below zero
    CHECK(NearHumanLevel({2}, 5, 1, 1));
    CHECK(!NearHumanLevel({2}, 5, 20, 30));
}

TEST(spread_weight_travel_picks_stay_as_before_with_the_switch_off)
{
    Settings settings;  // travelEnabled defaults to false
    CHECK(!TravelApplies(settings, false, 20, 20, {}));
    CHECK(!TravelApplies(settings, false, 1, 90, {}));
}

TEST(spread_weight_travel_picks_skip_cities_the_owner_band_and_online_humans)
{
    Settings settings;
    settings.travelEnabled = true;
    settings.protectHumanLevels = 5;
    CHECK(TravelApplies(settings, false, 20, 20, {}));
    CHECK(!TravelApplies(settings, true, 20, 20, {}));
    CHECK(!TravelApplies(settings, false, 55, 55, {}));
    CHECK(!TravelApplies(settings, false, 40, 60, {}));  // a bracket that overlaps the band
    CHECK(TravelApplies(settings, false, 20, 20, {80}));
    CHECK(!TravelApplies(settings, false, 20, 20, {24}));
    CHECK(!TravelApplies(settings, false, 10, 30, {33}));  // a bracket one human's level is near

    settings.travelBonus = 0.0;
    CHECK(!TravelApplies(settings, false, 20, 20, {}));
}

TEST(spread_weight_travel_weight_is_milder_than_a_placement_and_capped)
{
    Settings settings;
    CHECK_NEAR(TravelWeight(settings, 0), 1.0, 1e-9);
    CHECK_NEAR(TravelWeight(settings, 3), 1.5, 1e-9);
    CHECK_NEAR(TravelWeight(settings, 99), 1.5, 1e-9);
    CHECK(TravelWeight(settings, 3) < Weight(settings, 3));
    settings.travelBonus = 1.0;
    CHECK_NEAR(TravelWeight(settings, 3), 2.0, 1e-9);
}

TEST(spread_weight_protected_zones_keep_their_share)
{
    std::vector<double> const weights = PreserveProtectedShare({1.0, 1.0, 1.5, 1.0}, {true, false, false, true});
    double const total = weights[0] + weights[1] + weights[2] + weights[3];
    CHECK_NEAR((weights[0] + weights[3]) / total, 0.5, 1e-9);
    CHECK_NEAR(weights[0] / total, 0.25, 1e-9);
    CHECK_NEAR(weights[3] / total, 0.25, 1e-9);
    CHECK_NEAR(weights[2] / weights[1], 1.5, 1e-9);

    std::vector<double> const pair = PreserveProtectedShare({1.0, 1.5}, {true, false});
    CHECK_NEAR(pair[0] / (pair[0] + pair[1]), 0.5, 1e-9);
}

TEST(spread_weight_all_protected_zones_stay_uniform)
{
    std::vector<double> const weights = PreserveProtectedShare({1.0, 1.0}, {true, true});
    CHECK(weights.size() == 2);
    CHECK_NEAR(weights[0], 1.0, 1e-9);
    CHECK_NEAR(weights[1], 1.0, 1e-9);
}

TEST(spread_weight_no_protected_zones_keep_their_weights)
{
    std::vector<double> const weights = PreserveProtectedShare({1.0, 1.5}, {false, false});
    CHECK(weights.size() == 2);
    CHECK_NEAR(weights[0], 1.0, 1e-9);
    CHECK_NEAR(weights[1], 1.5, 1e-9);
}

TEST(spread_weight_empty_protected_zone_draw)
{
    CHECK(PreserveProtectedShare({}, {}).empty());
}

TEST(spread_weight_placement_with_humans_online_follows_the_range)
{
    Settings settings;
    settings.protectHumanLevels = 5;
    CHECK(Applies(settings, 20, false, {}));
    CHECK(!Applies(settings, 20, false, {23}));
    CHECK(Applies(settings, 20, false, {40}));

    settings.protectHumanLevels = 0;  // range off: online humans change nothing
    CHECK(Applies(settings, 20, false, {20}));
}

TEST(spread_weight_pick_index_follows_the_weights_and_the_number)
{
    std::vector<double> const weights = {1.0, 2.0, 1.0};
    CHECK(PickIndex(weights, 0.0) == 0);
    CHECK(PickIndex(weights, 0.24) == 0);
    CHECK(PickIndex(weights, 0.25) == 1);
    CHECK(PickIndex(weights, 0.74) == 1);
    CHECK(PickIndex(weights, 0.75) == 2);
    CHECK(PickIndex(weights, 0.999999) == 2);
    CHECK(PickIndex(weights, 1.0) == 2);  // the top of the range stays inside the list
    CHECK(PickIndex(weights, -3.0) == 0);
}

TEST(spread_weight_pick_index_edge_cases)
{
    CHECK(PickIndex({}, 0.5) == NO_PICK);
    CHECK(PickIndex({1.0}, 0.9) == 0);
    CHECK(PickIndex({0.0, 0.0}, 0.9) == 0);               // nothing positive: the first
    CHECK(PickIndex({0.0, 1.0}, 0.0) == 1);                // a weight 0 is never picked
    CHECK(PickIndex({-1.0, 1.0}, 0.3) == 1);
}

TEST(spread_weight_pick_index_keeps_an_empty_grid_in_play)
{
    // Three empty destinations (weight 1) against one grid with three bots (weight 2): the busy one gets two fifths of the
    // draws, each empty one a fifth. No hard cap.
    Settings settings;
    std::vector<double> const weights = {Weight(settings, 0), Weight(settings, 0), Weight(settings, 0), Weight(settings, 3)};
    std::mt19937 rnd(777);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    uint32_t counts[4] = {0, 0, 0, 0};
    uint32_t const draws = 50000;
    for (uint32_t d = 0; d < draws; ++d)
        ++counts[PickIndex(weights, unit(rnd))];

    CHECK_NEAR(double(counts[3]) / draws, 0.40, 0.02);
    CHECK_NEAR(double(counts[0]) / draws, 0.20, 0.02);
    CHECK(counts[0] > 0 && counts[1] > 0 && counts[2] > 0);
}

TEST(spread_weight_census_counts_grids_zones_and_humans)
{
    Census census;
    census.AddPlayer(GridKey(1, 31, 40), 331);
    census.AddPlayer(GridKey(1, 31, 40), 331);
    census.AddPlayer(GridKey(1, 31, 41), 331);
    census.AddPlayer(GridKey(0, 31, 40), 12);
    census.AddHuman(77);

    CHECK(census.InGrid(GridKey(1, 31, 40)) == 2);
    CHECK(census.InGrid(GridKey(0, 31, 40)) == 1);   // the map is part of the key
    CHECK(census.InGrid(GridKey(1, 5, 5)) == 0);
    CHECK(census.InZone(331) == 3);
    CHECK(census.InZone(12) == 1);
    CHECK(census.InZone(99) == 0);
    CHECK(census.HumanLevels().size() == 1 && census.HumanLevels()[0] == 77);
}

TEST(spread_weight_a_bot_does_not_count_itself_where_it_stands)
{
    CHECK(OthersHere(1, true) == 0);
    CHECK(OthersHere(3, true) == 2);
    CHECK(OthersHere(3, false) == 3);
    CHECK(OthersHere(0, true) == 0);  // a census older than the bot's move
}

TEST(spread_weight_census_refresh_is_due_at_the_interval_and_over_the_clock_wrap)
{
    CHECK(RefreshDue(false, 100, 100, 5000));
    CHECK(!RefreshDue(true, 4999, 0, 5000));
    CHECK(RefreshDue(true, 5000, 0, 5000));
    // the millisecond clock wrapped after the census was built
    CHECK(!RefreshDue(true, 1000, 0xFFFFFC00u, 5000));
    CHECK(RefreshDue(true, 5000, 0xFFFFFC00u, 5000));
}

TEST(spread_weight_travel_picks_load_fewer_zones_and_keep_every_zone_possible)
{
    // 40 bots of one bracket choose among 12 zones one after the other, each zone with a level bracket. The mean number of
    // zones in use falls with the weighting, and with the weighting on a zone that nobody uses still gets picked sometimes.
    Settings settings;
    settings.travelEnabled = true;
    settings.travelBonus = 1.0;
    auto zonesUsed = [&settings](bool weighted, uint32_t seed, uint32_t& emptyPicks)
    {
        std::mt19937 rnd(seed);
        std::uniform_real_distribution<double> unit(0.0, 1.0);
        std::vector<uint32_t> occupants(12, 0);
        for (uint32_t bot = 0; bot < 40; ++bot)
        {
            std::vector<double> weights(12, 1.0);
            if (weighted && TravelApplies(settings, false, 20, 30, {}))
                for (std::size_t i = 0; i < 12; ++i)
                    weights[i] = TravelWeight(settings, occupants[i]);
            std::size_t const pick = PickIndex(weights, unit(rnd));
            if (occupants[pick] == 0)
                ++emptyPicks;
            ++occupants[pick];
        }
        uint32_t used = 0;
        for (uint32_t n : occupants)
            used += n ? 1 : 0;
        return used;
    };

    double plain = 0, weighted = 0;
    uint32_t emptyPicks = 0, ignored = 0;
    uint32_t const runs = 300;
    for (uint32_t run = 0; run < runs; ++run)
    {
        plain += zonesUsed(false, 500 + run, ignored);
        weighted += zonesUsed(true, 500 + run, emptyPicks);
    }

    CHECK(weighted < plain);
    CHECK(weighted / runs > 6.0);
    CHECK(emptyPicks > 0);
}
