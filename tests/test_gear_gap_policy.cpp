#include "TestHarness.h"
#include "GearGapPolicy.h"

using namespace GearGapPolicy;

TEST(gear_gap_equip_and_replace_are_upgrades_whatever_the_slot)
{
    CHECK(IsUpgrade(true, false, false));
    CHECK(IsUpgrade(true, false, true));
}

TEST(gear_gap_bad_equip_counts_only_into_an_empty_slot)
{
    CHECK(IsUpgrade(false, true, true));
    CHECK(!IsUpgrade(false, true, false));
    CHECK(!IsUpgrade(false, false, true));
}

TEST(gear_gap_shirt_tabard_and_non_equip_are_no_gear)
{
    CHECK(!IsGearSlotType(0));
    CHECK(!IsGearSlotType(4));
    CHECK(!IsGearSlotType(19));
    CHECK(IsGearSlotType(1));
    CHECK(IsGearSlotType(13));
    CHECK(IsGearSlotType(26));
}

TEST(gear_gap_a_piece_is_very_poor_from_fifteen_levels_below_the_bot)
{
    CHECK(!IsPoorItem(30, 16));
    CHECK(IsPoorItem(30, 15));
    CHECK(IsPoorItem(30, 1));
    // No required level counts as level 1.
    CHECK(IsPoorItem(16, 0));
    CHECK(!IsPoorItem(15, 0));
}

TEST(gear_gap_counts_empty_and_very_poor_slots)
{
    SlotReading slots[5];
    slots[0] = { true, 28 };   // a good piece for level 32
    slots[1] = { false, 0 };   // empty
    slots[2] = { true, 1 };    // level 1 boots on a level 32 bot
    slots[3] = { true, 17 };   // exactly 15 levels below
    slots[4] = { true, 18 };
    CHECK(GapSlots(slots, 5, 32) == 3);
    CHECK(GapSlots(slots, 0, 32) == 0);
}

TEST(gear_gap_errand_needs_three_gaps_and_level_ten)
{
    CHECK(!ErrandWanted(true, 40, 2));
    CHECK(ErrandWanted(true, 40, 3));
    CHECK(!ErrandWanted(true, 9, 8));
    CHECK(ErrandWanted(true, 10, 3));
    CHECK(!ErrandWanted(false, 40, 8));
}

TEST(gear_gap_an_empty_main_hand_alone_sends_the_bot_shopping)
{
    // One gap (the weapon slot) is no errand by itself ...
    CHECK(!ErrandWanted(true, 55, 1));
    // ... but a bare main hand counts as the three gaps the errand wants.
    CHECK(ErrandGapSlots(1, true) == ERRAND_MIN_GAP_SLOTS);
    CHECK(ErrandWanted(true, 55, ErrandGapSlots(1, true)));
    // A worn main hand changes nothing, and more gaps than the minimum are kept.
    CHECK(ErrandGapSlots(1, false) == 1);
    CHECK(ErrandGapSlots(0, false) == 0);
    CHECK(ErrandGapSlots(8, true) == 8);
    CHECK(ErrandGapSlots(3, true) == 3);
    // The level floor and the switch still apply.
    CHECK(!ErrandWanted(true, 9, ErrandGapSlots(1, true)));
    CHECK(!ErrandWanted(false, 55, ErrandGapSlots(1, true)));
}

TEST(gear_gap_cooldowns_run_on_wrapping_milliseconds)
{
    CHECK(CooldownOver(0, 5, SCAN_COOLDOWN_MS));
    CHECK(!CooldownOver(1000, 1000 + SCAN_COOLDOWN_MS - 1, SCAN_COOLDOWN_MS));
    CHECK(CooldownOver(1000, 1000 + SCAN_COOLDOWN_MS, SCAN_COOLDOWN_MS));
    // The millisecond clock wraps at 2^32.
    CHECK(!CooldownOver(4294967000u, 100, SCAN_COOLDOWN_MS));
    CHECK(CooldownOver(4294967000u, 4294967000u + SCAN_COOLDOWN_MS, SCAN_COOLDOWN_MS));
}

TEST(gear_gap_effective_required_level_estimates_items_without_one)
{
    using GearGapPolicy::EffectiveRequiredLevel;
    CHECK(EffectiveRequiredLevel(46, 51) == 46);   // a required level wins
    CHECK(EffectiveRequiredLevel(0, 1) == 1);
    CHECK(EffectiveRequiredLevel(0, 35) == 30);    // Berylline Pads
    CHECK(EffectiveRequiredLevel(0, 52) == 47);    // Faux Warlock Slippers
    CHECK(EffectiveRequiredLevel(0, 65) == 60);
    CHECK(EffectiveRequiredLevel(0, 100) == 64);   // Outland greens
    CHECK(EffectiveRequiredLevel(0, 187) == 77);   // Northrend
    CHECK(EffectiveRequiredLevel(0, 333) == 84);   // Cataclysm
    CHECK(EffectiveRequiredLevel(0, 463) == 90);   // Pandaria
    // A level 60 bot in a level 47 piece is not very poor; the old reading (level 1) said it was.
    CHECK(!GearGapPolicy::IsPoorItem(60, EffectiveRequiredLevel(0, 52)));
}
