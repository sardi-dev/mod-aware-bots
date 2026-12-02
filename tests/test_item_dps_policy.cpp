#include "TestHarness.h"
#include "ItemDpsPolicy.h"

#include <cmath>

// BT-851: leather and mail armor (subclass 2 and 3) read as "ranged weapon" through the core's IsRangedWeapon().
TEST(item_dps_armor_never_feeds_a_weapon_bucket)
{
    CHECK(ItemDpsPolicy::Classify(false, true, 0) == ItemDpsPolicy::Bucket::None);
    CHECK(ItemDpsPolicy::Classify(false, true, 1000) == ItemDpsPolicy::Bucket::None);
    CHECK(ItemDpsPolicy::Classify(false, false, 0) == ItemDpsPolicy::Bucket::None);
}

TEST(item_dps_weapon_with_a_delay_keeps_its_bucket)
{
    CHECK(ItemDpsPolicy::Classify(true, true, 2800) == ItemDpsPolicy::Bucket::Ranged);
    CHECK(ItemDpsPolicy::Classify(true, false, 2800) == ItemDpsPolicy::Bucket::Melee);
}

TEST(item_dps_weapon_without_a_delay_has_no_dps)
{
    CHECK(ItemDpsPolicy::Classify(true, true, 0) == ItemDpsPolicy::Bucket::None);
    CHECK(ItemDpsPolicy::Classify(true, false, 0) == ItemDpsPolicy::Bucket::None);
}

TEST(item_dps_value_is_finite)
{
    CHECK(ItemDpsPolicy::DamagePerSecond(0.0f, 0.0f, 0) == 0.0f);
    CHECK(!std::isnan(ItemDpsPolicy::DamagePerSecond(0.0f, 0.0f, 0)));
    CHECK(ItemDpsPolicy::DamagePerSecond(100.0f, 300.0f, 2000) == 100.0f);
    CHECK(ItemDpsPolicy::DamagePerSecond(10.0f, 20.0f, 0) == 0.0f);
}

// BT-852: a sword or a staff is melee, a bow, gun or crossbow is ranged, whatever the core's own test says.
TEST(item_dps_ranged_by_subclass_only)
{
    CHECK(ItemDpsPolicy::IsRangedWeaponSubclass(2));
    CHECK(ItemDpsPolicy::IsRangedWeaponSubclass(3));
    CHECK(ItemDpsPolicy::IsRangedWeaponSubclass(18));
    CHECK(!ItemDpsPolicy::IsRangedWeaponSubclass(7));
    CHECK(!ItemDpsPolicy::IsRangedWeaponSubclass(10));
    CHECK(ItemDpsPolicy::Classify(true, ItemDpsPolicy::IsRangedWeaponSubclass(7), 2600) == ItemDpsPolicy::Bucket::Melee);
}
