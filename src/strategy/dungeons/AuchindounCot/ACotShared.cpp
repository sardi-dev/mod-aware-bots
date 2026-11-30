#include "ACotShared.h"
#include "AiObjectContext.h"
#include "TbcAuchindounCotPolicy.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "Spell.h"

bool ACot::Casting(Unit* unit, unsigned id)
{
    if (!unit)
        return false;
    for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
    {
        Spell* spell = unit->GetCurrentSpell(CurrentSpellTypes(slot));
        if (spell && spell->m_spellInfo && spell->m_spellInfo->Id == id)
            return true;
    }
    return false;
}
bool ACot::Protected(Unit* unit)
{
    return unit && TbcAuchindounCotPolicy::ProtectTarget(unit->GetEntry() == THRALL && unit->GetMapId() == 560,
        unit->GetTypeId() == TYPEID_PLAYER, unit->HasAura(CHAOS) && unit->GetMapId() == 555);
}
Unit* ACot::EscortAttacker(Player* bot)
{
    Unit* thrall = bot->FindNearestCreature(THRALL, 80.0f, true);
    if (!thrall)
        return nullptr;
    for (Unit* attacker : thrall->getAttackers())
        if (attacker && attacker->IsAlive() && bot->IsValidAttackTarget(attacker) && !Protected(attacker))
            return attacker;
    return nullptr;
}
Unit* ACot::SonicCaster(Player* bot)
{
    PlayerbotAI* ai = GET_PLAYERBOT_AI(bot);
    if (!ai)
        return nullptr;
    GuidVector const attackers = ai->GetAiObjectContext()->GetValue<GuidVector>("attackers")->Get();
    for (BotGuid const guid : attackers)
    {
        Unit* unit = ai->GetUnit(guid);
        if (Casting(unit, SONIC_BOOM))
            return unit;
    }
    return nullptr;
}
bool ACot::Active(Player* bot, std::string const& name)
{
    using namespace TbcAuchindounCotPolicy;
    if (name == "sl sonic")
    {
        Unit* boss = SonicCaster(bot);
        return boss && Retreat(true, true, bot->GetDistance2d(boss), 36.0f);
    }
    if (name == "sl traveler")
    {
        Unit* boss = bot->FindNearestCreature(VORPIL, 100.0f, true);
        Unit* add = bot->FindNearestCreature(TRAVELER, 80.0f, true);
        return FocusTraveler(PlayerBotSpec::IsDps(bot), PlayerBotSpec::IsTank(bot), PlayerBotSpec::IsRanged(bot),
            boss && boss->IsInCombat(), add && bot->GetVictim() != add && bot->IsValidAttackTarget(add));
    }
    if (name == "sl rain")
    {
        Unit* boss = bot->FindNearestCreature(VORPIL, 100.0f, true);
        return boss && Retreat(Casting(boss, RAIN) || boss->HasAura(RAIN) || bot->HasAura(RAIN), true, bot->GetDistance2d(boss), 12.0f);
    }
    if (name == "oh whirlwind")
    {
        Unit* boss = bot->FindNearestCreature(DRAKE, 80.0f, true);
        return boss && Retreat(Casting(boss, WHIRLWIND) || boss->HasAura(WHIRLWIND),
            PlayerBotSpec::IsMelee(bot) && !PlayerBotSpec::IsTank(bot), bot->GetDistance2d(boss), 10.0f);
    }
    if (name == "oh breath")
    {
        Unit* boss = bot->FindNearestCreature(EPOCH, 80.0f, true);
        return boss && AvoidBreath(Casting(boss, BREATH), PlayerBotSpec::IsTank(bot), boss->HasInArc(3.14159f, bot));
    }
    if (name == "oh interrupt")
        return InterruptHeal(Casting(bot->FindNearestCreature(SKARLOC, 80.0f, true), HOLY_LIGHT));
    if (name == "oh assist")
    {
        Unit* attacker = EscortAttacker(bot);
        return AssistEscort(attacker != nullptr, attacker != nullptr, bot->GetVictim() == attacker);
    }
    if (name == "acot stop")
    {
        Unit* victim = bot->GetVictim();
        if (Protected(victim))
            return true;
        for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
        {
            Spell* spell = bot->GetCurrentSpell(CurrentSpellTypes(slot));
            Unit* target = spell ? spell->m_targets.GetUnitTarget() : nullptr;
            if (spell && spell->m_spellInfo && !spell->m_spellInfo->IsPositive() && Protected(target))
                return true;
        }
    }
    return false;
}
