#pragma once

namespace FoodRecoveryPolicy
{
struct Auras
{
    bool food = false;
    bool drink = false;
};

// Healers need more mana for the next five-player pull; raids keep the existing threshold.
constexpr unsigned DungeonDrinkThreshold(bool healer, bool fivePlayerDungeon, unsigned drinkMana, unsigned healerMana)
{
    return healer && fivePlayerDungeon ? healerMana : drinkMana;
}
constexpr bool DungeonDrinkDue(float mana, bool healer, bool caster, unsigned threshold)
{
    return (healer || caster) && mana < threshold;
}

inline bool UseFood(Auras auras, bool buffActive = false) { return !auras.food && !buffActive; }
inline bool UseDrink(Auras auras, bool fallbackFood = false, bool buffActive = false)
{
    return !auras.drink && (!fallbackFood || !auras.food) && !buffActive;
}

inline bool HoldPosition(Auras auras, bool healthFull, bool manaFull, bool combat, bool groupLeft)
{
    return !combat && !groupLeft && ((auras.food && !healthFull) || (auras.drink && !manaFull));
}
}  // namespace FoodRecoveryPolicy
