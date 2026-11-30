#include "TestHarness.h"
#include "HealChoicePolicy.h"

#define CHECK_EQ(actual, expected) CHECK((actual) == (expected))

namespace
{
using HealChoicePolicy::Choose;
using HealChoicePolicy::Option;
using HealChoicePolicy::Situation;

// A level 60 Holy paladin of the Slave Pens run: Holy Shock (8.0 percent, instant), Holy Light (12.6), Divine Light (36.0)
// and Flash of Light (37.8) heal about 4100, 3900, 8500 and 5700 on a member with 5600 health.
constexpr std::uint32_t HOLY_SHOCK = 20473;
constexpr std::uint32_t HOLY_LIGHT = 635;
constexpr std::uint32_t DIVINE_LIGHT = 82326;
constexpr std::uint32_t FLASH_OF_LIGHT = 19750;
constexpr std::uint32_t CRITICAL = 25;
constexpr std::uint32_t MEMBER_HEALTH = 5600;

Option HolyShock() { return { HOLY_SHOCK, 80, 4100, 0 }; }
Option HolyLight() { return { HOLY_LIGHT, 126, 3900, 2500 }; }
Option DivineLight() { return { DIVINE_LIGHT, 360, 8500, 3000 }; }
Option FlashOfLight() { return { FLASH_OF_LIGHT, 378, 5700, 1500 }; }

Situation At(std::uint32_t healthPct, std::uint32_t manaPct, bool inCombat)
{
    return { MEMBER_HEALTH - MEMBER_HEALTH * healthPct / 100, healthPct, CRITICAL, manaPct, inCombat };
}
}  // namespace

// Underbog, 13:18:20: Flash of Light on a member at 51 percent right after a revive, nothing was fighting.
TEST(out_of_combat_a_half_hurt_member_gets_holy_light_not_flash_of_light)
{
    Option const options[] = { HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, At(51, 56, false)), HOLY_LIGHT);
}
TEST(out_of_combat_the_choice_does_not_depend_on_mana)
{
    Option const options[] = { HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, At(51, 100, false)), HOLY_LIGHT);
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, At(51, 5, false)), HOLY_LIGHT);
}
// Slave Pens, 13:02:06: Flash of Light on a member 9 percent short; 496 of 5729 landed.
TEST(in_combat_with_mana_a_wasteful_flash_of_light_becomes_the_cheapest_cover)
{
    Option const options[] = { HolyShock(), HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(options, 3, FLASH_OF_LIGHT, At(91, 98, true)), HOLY_SHOCK);
    Option const noShock[] = { HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(noShock, 2, FLASH_OF_LIGHT, At(91, 98, true)), HOLY_LIGHT);
}
TEST(in_combat_with_mana_a_heal_that_fits_the_deficit_stays)
{
    // 60 percent health: 2240 missing, Flash of Light heals 5700 (2.5 times), Holy Light 3900 (1.7 times).
    Option const options[] = { HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(options, 2, HOLY_LIGHT, At(60, 90, true)), HOLY_LIGHT);
    // 20 percent more missing (tank at 40 percent of 5600): 3360, Flash of Light is 1.7 times, within twice.
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, At(40, 90, true)), FLASH_OF_LIGHT);
}
TEST(in_combat_under_the_cheap_mana_the_cheapest_cover_wins_even_for_a_fitting_heal)
{
    Option const options[] = { HolyLight(), DivineLight(), FlashOfLight() };
    // 40 percent health, 3360 missing: Holy Light covers it (3360 of 3900), so Flash of Light and Divine Light give way.
    CHECK_EQ(Choose(options, 3, FLASH_OF_LIGHT, At(40, 39, true)), HOLY_LIGHT);
    CHECK_EQ(Choose(options, 3, DIVINE_LIGHT, At(40, 20, true)), HOLY_LIGHT);
    // At the threshold the mana is no longer short: the guard only acts on waste.
    CHECK_EQ(Choose(options, 3, FLASH_OF_LIGHT, At(40, 40, true)), FLASH_OF_LIGHT);
}
TEST(a_member_under_the_critical_threshold_in_a_fight_keeps_the_chain_choice)
{
    Option const options[] = { HolyShock(), HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(options, 3, FLASH_OF_LIGHT, At(24, 10, true)), FLASH_OF_LIGHT);
    CHECK_EQ(Choose(options, 3, FLASH_OF_LIGHT, At(5, 90, true)), FLASH_OF_LIGHT);
    // At the threshold itself the member is no longer critical.
    CHECK_EQ(Choose(options, 3, FLASH_OF_LIGHT, At(25, 10, true)), HOLY_SHOCK);
}
TEST(out_of_combat_even_a_critical_member_gets_the_cheap_heal)
{
    Option const options[] = { HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, At(10, 80, false)), HOLY_LIGHT);
}
TEST(nothing_is_swapped_for_a_more_expensive_spell)
{
    Option const options[] = { HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(options, 2, HOLY_LIGHT, At(40, 10, true)), HOLY_LIGHT);
    Option const flashOnly[] = { FlashOfLight() };
    CHECK_EQ(Choose(flashOnly, 1, FLASH_OF_LIGHT, At(40, 10, true)), FLASH_OF_LIGHT);
}
TEST(a_planned_spell_outside_the_list_is_never_swapped)
{
    Option const options[] = { HolyLight(), FlashOfLight() };
    CHECK_EQ(Choose(options, 2, 114163, At(40, 10, true)), 114163u);
    CHECK_EQ(Choose(options, 0, FLASH_OF_LIGHT, At(40, 10, false)), FLASH_OF_LIGHT);
}
TEST(a_member_at_full_health_changes_nothing)
{
    Option const options[] = { HolyLight(), FlashOfLight() };
    Situation const full = { 0, 100, CRITICAL, 20, false };
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, full), FLASH_OF_LIGHT);
}
// A tank with 30000 health at 70 percent: 9000 missing. Only Divine Light covers it, and it is cheaper than Flash of Light.
TEST(a_big_deficit_goes_to_the_cheaper_of_the_covering_heals)
{
    Option const options[] = { { HOLY_LIGHT, 126, 3900, 2500 }, { DIVINE_LIGHT, 360, 8500, 3000 }, { FLASH_OF_LIGHT, 378, 5700, 1500 } };
    Situation const tank = { 9000, 70, CRITICAL, 30, true };
    // Divine Light heals 8500 of 9000 (94 percent, covers); Holy Light 43 percent, Flash of Light 63 percent (covers).
    CHECK_EQ(Choose(options, 3, FLASH_OF_LIGHT, tank), DIVINE_LIGHT);
}
TEST(when_nothing_covers_the_most_health_per_mana_wins)
{
    Option const options[] = { { HOLY_LIGHT, 126, 3900, 2500 }, { FLASH_OF_LIGHT, 378, 5700, 1500 } };
    // 20000 missing: Holy Light heals 19 percent, Flash of Light 28 percent; per mana Holy Light is three times better.
    Situation const tank = { 20000, 60, CRITICAL, 30, true };
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, tank), HOLY_LIGHT);
}
TEST(best_skips_options_without_a_cost_or_a_heal)
{
    Option const options[] = { { 1, 0, 9000, 0 }, { 2, 100, 0, 0 }, { 3, 400, 5000, 0 } };
    CHECK_EQ(HealChoicePolicy::Best(options, 3, 2000), 2);
    CHECK_EQ(HealChoicePolicy::Best(options, 0, 2000), -1);
}
TEST(equal_cost_covers_prefer_the_faster_cast_but_never_cause_a_swap)
{
    // Priest: Flash Heal and Greater Heal cost the same (5.9 percent); both cover, so the 1.5 s cast ranks first, and since
    // the cost is the same the chain's choice stays.
    Option const options[] = { { 2060, 59, 9000, 2500 }, { 2061, 59, 6000, 1500 } };
    Situation const member = { 3000, 70, CRITICAL, 30, true };
    CHECK_EQ(HealChoicePolicy::Best(options, 2, member.missingHealth), 1);
    CHECK_EQ(Choose(options, 2, 2060, member), 2060u);
}
TEST(priest_heal_beats_flash_heal_for_a_small_deficit)
{
    Option const options[] = { { 2050, 19, 3000, 2500 }, { 2061, 59, 6000, 1500 }, { 2060, 59, 9000, 2500 } };
    Situation const member = { 2500, 55, CRITICAL, 35, true };
    CHECK_EQ(Choose(options, 3, 2061, member), 2050u);
    CHECK_EQ(Choose(options, 3, 2060, member), 2050u);
}
TEST(the_class_tables_hold_the_costs_of_the_class_sheets)
{
    std::size_t count = 0;
    auto const* paladin = HealChoicePolicy::HealsOf(HealChoicePolicy::CLASS_PALADIN, count);
    CHECK_EQ(count, std::size_t(4));
    CHECK_EQ(paladin[1].spellId, 635u);
    CHECK_EQ(paladin[1].costTenths, 126u);
    CHECK_EQ(paladin[3].costTenths, 378u);

    auto const* priest = HealChoicePolicy::HealsOf(HealChoicePolicy::CLASS_PRIEST, count);
    CHECK_EQ(count, std::size_t(3));
    CHECK_EQ(priest[0].costTenths, 19u);

    auto const* shaman = HealChoicePolicy::HealsOf(HealChoicePolicy::CLASS_SHAMAN, count);
    CHECK_EQ(count, std::size_t(3));
    CHECK_EQ(shaman[2].costTenths, 343u);

    auto const* druid = HealChoicePolicy::HealsOf(HealChoicePolicy::CLASS_DRUID, count);
    CHECK_EQ(count, std::size_t(3));
    CHECK_EQ(druid[0].costTenths, 102u);
}
TEST(classes_with_nothing_to_choose_between_have_no_table)
{
    std::size_t count = 99;
    CHECK(HealChoicePolicy::HealsOf(10, count) == nullptr);  // monk: Surging Mist is the only direct heal
    CHECK_EQ(count, std::size_t(0));
    CHECK(HealChoicePolicy::HealsOf(1, count) == nullptr);
}
TEST(every_class_table_fits_the_option_list)
{
    for (std::uint8_t classId : { HealChoicePolicy::CLASS_PALADIN, HealChoicePolicy::CLASS_PRIEST, HealChoicePolicy::CLASS_SHAMAN, HealChoicePolicy::CLASS_DRUID })
    {
        std::size_t count = 0;
        HealChoicePolicy::HealsOf(classId, count);
        CHECK(count > 0 && count <= HealChoicePolicy::MAX_OPTIONS);
    }
}

// Selfless Healer: each Judgment adds a stack, three make Flash of Light instant and free.
TEST(selfless_healer_stacks_make_flash_of_light_cheaper_then_free)
{
    CHECK_EQ(HealChoicePolicy::FlashOfLightCost(378, 0), 378u);
    CHECK_EQ(HealChoicePolicy::FlashOfLightCost(378, 1), 245u);
    CHECK_EQ(HealChoicePolicy::FlashOfLightCost(378, 2), 113u);
    CHECK_EQ(HealChoicePolicy::FlashOfLightCost(378, 3), 0u);
    CHECK_EQ(HealChoicePolicy::FlashOfLightCost(378, 9), 0u);
}
TEST(a_free_flash_of_light_is_not_swapped_for_a_spell_that_costs_mana)
{
    Option const options[] = { HolyLight(), { FLASH_OF_LIGHT, 0, 5700, 0 } };
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, At(51, 20, false)), FLASH_OF_LIGHT);
    CHECK_EQ(Choose(options, 2, FLASH_OF_LIGHT, At(91, 98, true)), FLASH_OF_LIGHT);
}
