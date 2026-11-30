#include "MTActions.h"
#include "MTShared.h"
#include "SpellMgr.h"
#include <algorithm>
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "TbcOutlandPolicy.h"
#include "EncounterHelpers.h"
#include "Spell.h"

bool MtShellAction::Execute(Event)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !TbcOutlandPolicy::StopShell(target->GetEntry() == MTShared::PANDEMONIUS, target->HasAura(MTShared::DARK_SHELL) || target->HasAura(MTShared::DARK_SHELL_H)))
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

bool MtBeaconAction::Execute(Event)
{
    Unit* beacon = bot->FindNearestCreature(MTShared::BEACON, 80.0f, true);
    return beacon && AI_VALUE(Unit*, "current target") != beacon && Attack(beacon);
}

namespace
{
float FrostRadius()
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(MTShared::FROST_NOVA);
    float radius = 0.0f;
    if (info)
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            radius = std::max(radius, info->Effects[i].CalcRadius());
    return radius;
}
}

bool MtFrostAction::Execute(Event)
{
    Unit* boss = bot->FindNearestCreature(MTShared::SHAFFAR, 100.0f, true);
    float const radius = FrostRadius();
    if (!boss || !TbcOutlandPolicy::RetreatFrost(PlayerBotSpec::IsRanged(bot), boss->IsInCombat(), bot->GetDistance2d(boss), radius))
        return false;
    return MoveAway(boss, radius + 3.0f - bot->GetDistance2d(boss));
}
