#pragma once

#include <cstdint>

namespace FoodRecoveryPolicy
{
struct Auras
{
    bool food = false;
    bool drink = false;
    // Time left on the longest food or drink aura, in ms.
    uint32_t msLeft = 0;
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

// Ticket 210: the AI's stand state sync (AC parity) stood every idle bot up on its next tick, which ended the food or
// drink aura a moment after the bot sat down, and the bot ate again. It still mirrors a leader who sits down, but leaves
// a recovering bot seated.
enum class StandSync
{
    Keep,
    Sit,
    Stand
};
constexpr StandSync MirrorStand(bool hasLeader, bool leaderSitting, bool idleTick, bool botMoving, bool leaderNear,
                                bool sitting, bool recovering)
{
    if (!idleTick)
        return StandSync::Keep;
    if (hasLeader && leaderSitting)
        return !botMoving && leaderNear ? StandSync::Sit : StandSync::Keep;
    if (recovering)
        return StandSync::Keep;
    return hasLeader || sitting ? StandSync::Stand : StandSync::Keep;
}

// A cast stands a seated bot up and ends its food or drink. While it recovers, only a cast that answers a fight goes
// ahead; buffs, mounts and top ups wait until it is full. A cast answers a fight when a group member near the bot is in
// combat, or when its aim is another unit that is an enemy, an ally in combat or a dead ally. The same rule serves a
// unit cast, a ground cast sent through the unit cast (its aim is the unit at the spot) and a cast at x, y, z (its aim
// is the bot's current target), so the action's own check and the cast never disagree.
struct Aim
{
    bool other = false;
    bool hostile = false;
    bool inCombat = false;
    bool dead = false;
};
constexpr bool CastAllowed(bool recovering, bool groupFighting, Aim aim)
{
    return !recovering || groupFighting || (aim.other && (aim.hostile || aim.inCombat || aim.dead));
}

// A cast refused for food or drink holds the bot's next decision this long, so a refused action does not repeat on
// every tick (0.1 s with a player leader) until the meal ends.
constexpr uint32_t REFUSED_CAST_BACKOFF_MS = 1000;

// A sit that ends with at least this much of its aura left while the bot still needed it was cut short.
constexpr uint32_t EARLY_END_SLACK_MS = 1000;

// The food or drink sit a bot was last seen in.
struct Watch
{
    bool food = false;
    bool drink = false;
    uint32_t endsAtMs = 0;
};

constexpr bool EndedEarly(Watch seen, bool recovering, uint32_t nowMs, bool healthFull, bool manaFull)
{
    if (recovering || (!seen.food && !seen.drink))
        return false;
    bool const needed = (seen.food && !healthFull) || (seen.drink && !manaFull);
    return needed && seen.endsAtMs > nowMs + EARLY_END_SLACK_MS;
}
}  // namespace FoodRecoveryPolicy
