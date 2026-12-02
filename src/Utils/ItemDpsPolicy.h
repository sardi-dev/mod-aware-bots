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
