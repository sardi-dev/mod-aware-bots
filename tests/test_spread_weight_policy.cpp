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
