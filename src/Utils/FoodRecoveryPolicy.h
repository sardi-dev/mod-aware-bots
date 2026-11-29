#pragma once

namespace FoodRecoveryPolicy
{
struct Auras
{
    bool food = false;
    bool drink = false;
};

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
