#include "TestHarness.h"
#include "TankOffhealPolicy.h"

namespace
{
constexpr std::uint32_t LOW = 45;
constexpr std::uint32_t CRITICAL = 20;
}

TEST(tank_offheal_without_a_healer_starts_at_the_low_threshold)
{
    CHECK(TankOffhealPolicy::MayHeal(false, 44, LOW, CRITICAL));
    CHECK(!TankOffhealPolicy::MayHeal(false, 45, LOW, CRITICAL));
    CHECK(TankOffhealPolicy::MayHeal(false, 1, LOW, CRITICAL));
}
// 09:01:51 to 09:02:05 in the Slave Pens run: the tank healed itself five times with the healer next to it.
TEST(tank_offheal_with_a_healer_in_reach_keeps_to_the_critical_threshold)
{
    CHECK(!TankOffhealPolicy::MayHeal(true, 44, LOW, CRITICAL));
    CHECK(!TankOffhealPolicy::MayHeal(true, 35, LOW, CRITICAL));
    CHECK(!TankOffhealPolicy::MayHeal(true, 20, LOW, CRITICAL));
    CHECK(TankOffhealPolicy::MayHeal(true, 19, LOW, CRITICAL));
}
TEST(tank_offheal_never_heals_above_the_low_threshold)
{
    for (std::uint32_t health = LOW; health <= 100; ++health)
    {
        CHECK(!TankOffhealPolicy::MayHeal(false, health, LOW, CRITICAL));
        CHECK(!TankOffhealPolicy::MayHeal(true, health, LOW, CRITICAL));
    }
}

namespace
{
constexpr std::uint32_t MEDIUM = 65;
}

// BT-731: the out-of-combat top-up of a Retribution or Protection paladin uses the same rule with the medium threshold.
TEST(paladin_top_up_without_a_healer_starts_at_the_medium_threshold)
{
    CHECK(TankOffhealPolicy::MayHeal(false, 64, MEDIUM, CRITICAL));
    CHECK(TankOffhealPolicy::MayHeal(false, 51, MEDIUM, CRITICAL));
    CHECK(!TankOffhealPolicy::MayHeal(false, 65, MEDIUM, CRITICAL));
    CHECK(!TankOffhealPolicy::MayHeal(false, 85, MEDIUM, CRITICAL));
}
TEST(paladin_top_up_with_a_healer_in_reach_leaves_a_member_at_51_percent_alone)
{
    CHECK(!TankOffhealPolicy::MayHeal(true, 51, MEDIUM, CRITICAL));
    CHECK(!TankOffhealPolicy::MayHeal(true, 20, MEDIUM, CRITICAL));
    CHECK(TankOffhealPolicy::MayHeal(true, 19, MEDIUM, CRITICAL));
}
