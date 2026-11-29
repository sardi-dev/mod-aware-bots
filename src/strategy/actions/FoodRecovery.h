#pragma once

#include "FoodRecoveryPolicy.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"

namespace FoodRecovery
{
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
        result.food |= kind == SPELL_SPECIFIC_FOOD || kind == SPELL_SPECIFIC_FOOD_AND_DRINK;
        result.drink |= kind == SPELL_SPECIFIC_DRINK || kind == SPELL_SPECIFIC_FOOD_AND_DRINK;
    }
    return result;
}

inline bool HoldPosition(PlayerbotAI* ai, Player* bot)
{
    Player* master = ai->GetMaster();
    bool const groupLeft = bot->GetGroup() && master && master != bot &&
        (master->FindMap() != bot->FindMap() || !bot->IsWithinDistInMap(master, 25.0f));
    uint32 const maxMana = bot->GetMaxPower(POWER_MANA);
    return FoodRecoveryPolicy::HoldPosition(ReadAuras(bot), bot->GetHealth() >= bot->GetMaxHealth(),
        !maxMana || bot->GetPower(POWER_MANA) >= maxMana, bot->IsInCombat(), groupLeft);
}
}  // namespace FoodRecovery
