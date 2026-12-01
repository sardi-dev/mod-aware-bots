#include "TestHarness.h"
#include "FastWalkBudget.h"

using namespace FastWalkBudget;

namespace
{
constexpr uint32_t T0 = 1000000;
}  // namespace

TEST(fast_walk_budget_gives_places_up_to_the_cap)
{
    Budget budget;
    for (uint64_t guid = 1; guid <= CAP; ++guid)
        CHECK(budget.Claim(guid, T0));
    CHECK(!budget.Claim(CAP + 1, T0));
    CHECK(budget.Held() == CAP);
}

TEST(fast_walk_budget_keeps_a_held_place_and_frees_it_on_release)
{
    Budget budget;
    for (uint64_t guid = 1; guid <= CAP; ++guid)
        budget.Claim(guid, T0);
    CHECK(budget.Claim(5, T0 + 1000));
    budget.Release(5);
    CHECK(budget.Claim(CAP + 1, T0 + 2000));
    CHECK(!budget.Claim(5, T0 + 3000));
}

TEST(fast_walk_budget_expires_places_after_the_hold)
{
    Budget budget;
    for (uint64_t guid = 1; guid <= CAP; ++guid)
        budget.Claim(guid, T0);
    CHECK(!budget.Claim(CAP + 1, T0 + HOLD_MS - 1));
    CHECK(budget.Claim(CAP + 1, T0 + HOLD_MS));
}

TEST(fast_walk_budget_handles_the_timer_wrap)
{
    Budget budget;
    uint32_t const nearWrap = 0xFFFFFFFFu - 1000;
    for (uint64_t guid = 1; guid <= CAP; ++guid)
        budget.Claim(guid, nearWrap);
    CHECK(!budget.Claim(CAP + 1, nearWrap + 2000));
    CHECK(budget.Claim(CAP + 1, nearWrap + HOLD_MS));
}
