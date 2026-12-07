/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "EquipChoicePolicy.h"
#include "TestHarness.h"

TEST(equip_choice_fills_empty_slots_only_for_equip_usage)
{
    CHECK(EquipChoicePolicy::ShouldEquip(true, true, 0.0f, 0.0f, 1.0f));
    CHECK(!EquipChoicePolicy::ShouldEquip(true, false, 0.0f, 0.0f, 1.0f));
    CHECK(EquipChoicePolicy::ShouldEquip(true, true, -1.0f, 0.0f, 1.0f));
}

TEST(equip_choice_preserves_filled_slot_comparisons)
{
    CHECK(!EquipChoicePolicy::ShouldEquip(false, true, 0.0f, 0.0f, 1.0f));
    CHECK(!EquipChoicePolicy::ShouldEquip(false, true, 10.0f, 10.0f, 1.0f));
    CHECK(EquipChoicePolicy::ShouldEquip(false, false, 11.0f, 10.0f, 1.0f));
    CHECK(!EquipChoicePolicy::ShouldEquip(false, true, 11.0f, 10.0f, 1.1f));
    CHECK(EquipChoicePolicy::ShouldEquip(false, true, 12.0f, 10.0f, 1.1f));
}
