#include "ACotActions.h"
#include "ACotShared.h"
#include "MopSmShared.h"
#include "Playerbots.h"
#include "Spell.h"
#include <cmath>

bool ACotAttackAction::Execute(Event)
{
    if (!ACot::Active(bot, getName()))
        return false;
    Unit* target = getName() == "sl traveler" ? bot->FindNearestCreature(ACot::TRAVELER, 80.0f, true) : ACot::EscortAttacker(bot);
    return target && Attack(target);
}
bool ACotMoveAction::Execute(Event)
{
    if (!ACot::Active(bot, getName()))
        return false;
    unsigned entry = getName() == "sl rain" ? ACot::VORPIL : getName() == "oh whirlwind" ? ACot::DRAKE : ACot::EPOCH;
    Unit* boss = getName() == "sl sonic" ? ACot::SonicCaster(bot) : bot->FindNearestCreature(entry, 100.0f, true);
    if (!boss)
        return false;
    bot->CastStop();
    if (getName() == "oh breath")
    {
        float const angle = boss->GetOrientation() + 3.14159f;
        float const distance = bot->GetDistance2d(boss) < 5.0f ? 5.0f : bot->GetDistance2d(boss);
        return MoveTo(bot->GetMapId(), boss->GetPositionX() + std::cos(angle) * distance,
            boss->GetPositionY() + std::sin(angle) * distance, boss->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_COMBAT, true, false);
    }
    float const safe = getName() == "sl sonic" ? 36.0f : getName() == "sl rain" ? 12.0f : 10.0f;
    return MoveAway(boss, safe - bot->GetDistance2d(boss) + 1.0f);
}
bool ACotStopAction::Execute(Event)
{
    bool stopped = false;
    if (ACot::Protected(bot->GetVictim()))
    {
        bot->AttackStop();
        stopped = true;
    }
    for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
    {
        Spell* spell = bot->GetCurrentSpell(CurrentSpellTypes(slot));
        if (spell && spell->m_spellInfo && !spell->m_spellInfo->IsPositive() && ACot::Protected(spell->m_targets.GetUnitTarget()))
        {
            bot->InterruptSpell(CurrentSpellTypes(slot));
            stopped = true;
        }
    }
    return stopped;
}
bool ACotInterruptAction::Execute(Event)
{
    Unit* boss = bot->FindNearestCreature(ACot::SKARLOC, 80.0f, true);
    return ACot::Casting(boss, ACot::HOLY_LIGHT) && !MopScarletMonastery::CastInterrupt(botAI, boss).empty();
}
