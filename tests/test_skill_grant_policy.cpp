#include "SkillGrantPolicy.h"
#include "TestHarness.h"

using namespace SkillGrantPolicy;

namespace
{
// First Aid: the bandages unlock at 1, 40, 80, 115, 150, 180, 210, 240 ... (SkillLineAbility.dbc, learned with the skill).
std::vector<std::uint32_t> FirstAid() { return {1, 40, 80, 115, 150}; }
}  // namespace

TEST(skill_grant_reached_counts_the_thresholds_a_value_has_passed)
{
    std::vector<std::uint32_t> const t = FirstAid();
    CHECK(Reached(t, 0) == 0);
    CHECK(Reached(t, 1) == 1);
    CHECK(Reached(t, 39) == 1);
    CHECK(Reached(t, 40) == 2);
    CHECK(Reached(t, 149) == 4);
    CHECK(Reached(t, 600) == 5);
    CHECK(Reached({}, 300) == 0);
}

TEST(skill_grant_the_first_ask_always_goes_and_later_ones_only_after_a_new_threshold)
{
    CHECK(NeedsAsk(false, 0, 0));
    CHECK(NeedsAsk(false, 0, 3));
    CHECK(!NeedsAsk(true, 2, 2));
    CHECK(NeedsAsk(true, 2, 3));
    // A value that fell (a reset) asks for nothing.
    CHECK(!NeedsAsk(true, 3, 1));
}

TEST(skill_grant_a_value_stuck_between_two_thresholds_asks_once)
{
    std::vector<std::uint32_t> const t = FirstAid();
    std::size_t last = 0;
    bool asked = false;
    int asks = 0;
    for (std::uint32_t value = 1; value < 80; ++value)
    {
        std::size_t const now = Reached(t, value);
        if (NeedsAsk(asked, last, now))
        {
            ++asks;
            asked = true;
            last = now;
        }
    }
    CHECK(asks == 2);  // at value 1 and when it reaches 40
}
