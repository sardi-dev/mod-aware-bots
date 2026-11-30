#include "BFActions.h"
#include "BFShared.h"
#include "Spell.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "TbcOutlandPolicy.h"
#include "EncounterHelpers.h"

bool BfNovaAction::Execute(Event)
{
    Unit* boss = bot->FindNearestCreature(BFShared::KELIDAN, 100.0f, true);
    if (!boss || !TbcOutlandPolicy::RetreatNova(PlayerBotSpec::IsTank(bot), boss->HasAura(BFShared::BURNING_NOVA), bot->GetDistance2d(boss)))
        return false;
    bot->CastStop();
    return MoveAway(boss, TbcOutlandPolicy::NovaSafeDistance - bot->GetDistance2d(boss) + 1.0f);
}

bool BfDominationAction::Execute(Event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !TbcOutlandPolicy::AvoidDominatedAlly(target->GetTypeId() == TYPEID_PLAYER, target->HasAura(BFShared::DOMINATION)))
        return false;
    if (bot->GetVictim() == target)
        bot->AttackStop();
    for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
    {
        Spell* spell = bot->GetCurrentSpell(CurrentSpellTypes(slot));
        if (spell && spell->m_targets.GetUnitTargetGUID() == target->GetGUID())
            bot->InterruptSpell(CurrentSpellTypes(slot));
    }
    return true;
}

bool BfSpreadAction::Execute(Event)
{
    Player* near = EncounterHelpers::GetNearestPlayerInRadius(bot, TbcOutlandPolicy::SpreadDistance);
    return near && FleePosition(*near, TbcOutlandPolicy::SpreadDistance);
}
