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
// seated cannot be recovering; the aura scan only runs for a seated bot.
inline bool Recovering(PlayerbotAI* ai, Player* bot) { return bot->IsSitState() && HoldPosition(ai, bot); }

// Range around the bot in which a group member's fight counts for a spot cast.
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

// Whether a cast at a spot may stand the bot up now (build 81 review: Healing Rain or an area spell at a pull).
inline bool SpotCastAllowed(PlayerbotAI* ai, Player* bot)
{
    if (!bot->IsSitState())
        return true;
    bool const recovering = Recovering(ai, bot);
    return FoodRecoveryPolicy::SpotCastAllowed(recovering, recovering && GroupFighting(bot));
}

// Whether a cast at this target may stand the bot up now (ticket 210).
inline bool CastAllowed(PlayerbotAI* ai, Player* bot, Unit const* target)
{
    if (!bot->IsSitState())
        return true;
    bool const self = !target || target == bot;
    return FoodRecoveryPolicy::CastAllowed(Recovering(ai, bot), self, !self && bot->IsHostileTo(target),
        !self && target->IsInCombat(), !self && !target->IsAlive());
}
}  // namespace FoodRecovery
