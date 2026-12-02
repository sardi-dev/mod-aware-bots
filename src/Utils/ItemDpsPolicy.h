#pragma once

// BT-851: which weapon-damage bucket an item feeds in the stat weights, if any.
// The core's ItemTemplate::IsRangedWeapon() is `Class == WEAPON || SubClass == BOW || SubClass == GUN ||
// SubClass == CROSSBOW` with no parentheses around the class test, so it is also true for every armor item of
// subclass 2 (leather) and 3 (mail), whose damage is 0 and whose delay is 0. Their damage per second was 0 / 0 = NaN,
// the item's whole score became NaN, and a NaN never wins a comparison: a hunter, shaman, rogue, druid or monk could
// not value or choose any leather or mail piece. Only a weapon with a delay has a damage per second.
namespace ItemDpsPolicy
{
enum class Bucket
{
    None,
    Melee,
    Ranged,
};

// BT-852: the same core test put every melee weapon in the ranged bucket, so the melee classes weighed weapon damage at the
// ranged weight. The module decides by subclass itself (bow 2, gun 3, crossbow 18), so it is right on a core with or
// without the bracket fix.
constexpr unsigned SUBCLASS_BOW = 2;
constexpr unsigned SUBCLASS_GUN = 3;
constexpr unsigned SUBCLASS_CROSSBOW = 18;

inline bool IsRangedWeaponSubclass(unsigned subClass)
{
    return subClass == SUBCLASS_BOW || subClass == SUBCLASS_GUN || subClass == SUBCLASS_CROSSBOW;
}

inline Bucket Classify(bool isWeapon, bool coreSaysRanged, unsigned delayMs)
{
    if (!isWeapon || delayMs == 0)
        return Bucket::None;
    return coreSaysRanged ? Bucket::Ranged : Bucket::Melee;
}

inline float DamagePerSecond(float damageMin, float damageMax, unsigned delayMs)
{
    return delayMs ? (damageMin + damageMax) * 1000.0f / 2.0f / float(delayMs) : 0.0f;
}
}
