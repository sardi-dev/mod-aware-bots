#pragma once

#include "FoodRecoveryPolicy.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"

namespace FoodRecovery
{
// Leash for a seated bot: beyond it the bot stands up and follows its leader.
constexpr float LEADER_LEASH = 25.0f;

inline FoodRecoveryPolicy::Auras ReadAuras(Player* bot)
{
    FoodRecoveryPolicy::Auras result;
    for (auto const& entry : bot->GetAppliedAuras())
    {
        AuraApplication const* app = entry.second;
        Aura const* aura = app ? app->GetBase() : nullptr;
        if (!aura || !app->IsPositive())
            continue;
        SpellSpecificType const kind = aura->GetSpellInfo()->GetSpellSpecific();
        bool const food = kind == SPELL_SPECIFIC_FOOD || kind == SPELL_SPECIFIC_FOOD_AND_DRINK;
        bool const drink = kind == SPELL_SPECIFIC_DRINK || kind == SPELL_SPECIFIC_FOOD_AND_DRINK;
        if (!food && !drink)
            continue;
        result.food |= food;
        result.drink |= drink;
        if (aura->GetDuration() > 0 && uint32(aura->GetDuration()) > result.msLeft)
            result.msLeft = uint32(aura->GetDuration());
    }
    return result;
}

inline bool LeaderLeft(PlayerbotAI* ai, Player* bot)
{
    Player* master = ai->GetMaster();
    return bot->GetGroup() && master && master != bot &&
        (master->FindMap() != bot->FindMap() || !bot->IsWithinDistInMap(master, LEADER_LEASH));
}

inline bool ManaFull(Player* bot)
{
    uint32 const maxMana = bot->GetMaxPower(POWER_MANA);
    return !maxMana || bot->GetPower(POWER_MANA) >= maxMana;
}

inline bool HoldPosition(PlayerbotAI* ai, Player* bot, FoodRecoveryPolicy::Auras const& auras)
{
    return FoodRecoveryPolicy::HoldPosition(auras, bot->GetHealth() >= bot->GetMaxHealth(), ManaFull(bot),
        bot->IsInCombat(), LeaderLeft(ai, bot));
}

inline bool HoldPosition(PlayerbotAI* ai, Player* bot) { return HoldPosition(ai, bot, ReadAuras(bot)); }

// The core sits a unit down when a food or drink aura lands and removes the aura when it stands, so a bot that is not
// seated cannot be recovering. The reading is kept for the AI tick (PlayerbotAI::IsFoodRecovering).
inline bool Recovering(PlayerbotAI* ai, Player* bot) { return bot->IsSitState() && ai->IsFoodRecovering(); }

// Range around the bot in which a group member's fight counts.
constexpr float GROUP_FIGHT_RANGE = 60.0f;

inline bool GroupFighting(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsInWorld() && member->FindMap() == bot->FindMap() &&
            member->IsInCombat() && bot->IsWithinDistInMap(member, GROUP_FIGHT_RANGE))
            return true;
    }
    return false;
}

inline FoodRecoveryPolicy::Aim AimAt(Player* bot, Unit const* unit)
{
    FoodRecoveryPolicy::Aim aim;
    if (!unit || unit == bot || !unit->IsInWorld() || unit->FindMap() != bot->FindMap())
        return aim;
    // A dead enemy (a corpse left as the current target) answers no fight; a dead ally waits for a raise.
    bool const enemy = bot->IsHostileTo(unit);
    bool const alive = unit->IsAlive();
    aim.other = true;
    aim.hostile = enemy && alive;
    aim.inCombat = unit->IsInCombat();
    aim.dead = !enemy && !alive;
    return aim;
}

// Whether a cast aimed at this unit may stand the bot up now (ticket 210). A ground spell passes the unit at its spot,
// a cast at x, y, z the unit its caller names or the bot's current target.
inline bool CastAllowed(PlayerbotAI* ai, Player* bot, Unit const* aim)
{
    if (!Recovering(ai, bot))
        return true;
    FoodRecoveryPolicy::Aim const read = AimAt(bot, aim);
    return FoodRecoveryPolicy::CastAllowed(true, false, read) || FoodRecoveryPolicy::CastAllowed(true, GroupFighting(bot), read);
}
}  // namespace FoodRecovery
