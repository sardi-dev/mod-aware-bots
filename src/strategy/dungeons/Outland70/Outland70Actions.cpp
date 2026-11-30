#include "Outland70Actions.h"
#include "Outland70Shared.h"
#include "MopSmShared.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "Spell.h"

bool Outland70Attack::Execute(Event)
{
    return Outland70::Active(bot, getName()) && Attack(Outland70::Target(bot, getName()));
}
bool Outland70Move::Execute(Event)
{
    if (!Outland70::Active(bot, getName()))
        return false;
    if (getName() == "o70 dance")
    {
        Player* near = EncounterHelpers::GetNearestPlayerInRadius(bot, 10.0f);
        return near && FleePosition(*near, 10.0f);
    }
    Unit* boss = bot->FindNearestCreature(20885, 80.0f, true);
    if (!boss)
        return false;
    bot->CastStop();
    return MoveAway(boss, 11.0f - bot->GetDistance2d(boss));
}
bool Outland70Stop::Execute(Event)
{
    bool stopped = false;
    if (Outland70::Protected(bot->GetVictim()))
    {
        bot->AttackStop();
        stopped = true;
    }
    for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
    {
        Spell* spell = bot->GetCurrentSpell(CurrentSpellTypes(slot));
        if (spell && spell->m_spellInfo && !spell->m_spellInfo->IsPositive() && Outland70::Protected(spell->m_targets.GetUnitTarget()))
        {
            bot->InterruptSpell(CurrentSpellTypes(slot));
            stopped = true;
        }
    }
    return stopped;
}
bool Outland70Interrupt::Execute(Event)
{
    Unit* boss = bot->FindNearestCreature(20912, 80.0f, true);
    return Outland70::Active(bot, getName()) && !MopScarletMonastery::CastInterrupt(botAI, boss).empty();
}
