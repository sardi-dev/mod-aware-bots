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
