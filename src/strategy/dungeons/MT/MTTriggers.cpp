#include "MTTriggers.h"
#include "MTShared.h"
#include "SpellMgr.h"
#include <algorithm>
#include "Spell.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "TbcOutlandPolicy.h"
#include "EncounterHelpers.h"

bool MtShellTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !TbcOutlandPolicy::StopShell(target->GetEntry() == MTShared::PANDEMONIUS, target->HasAura(MTShared::DARK_SHELL) || target->HasAura(MTShared::DARK_SHELL_H)))
        return false;
    if (bot->GetVictim() == target)
        return true;
    for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
    {
        Spell* spell = bot->GetCurrentSpell(CurrentSpellTypes(slot));
        if (spell && spell->m_targets.GetUnitTargetGUID() == target->GetGUID())
            return true;
    }
    return false;
}

bool MtBeaconTrigger::IsActive()
{
    Unit* boss = bot->FindNearestCreature(MTShared::SHAFFAR, 100.0f, true);
    Unit* beacon = bot->FindNearestCreature(MTShared::BEACON, 80.0f, true);
    return boss && boss->IsInCombat() && TbcOutlandPolicy::FocusBeacon(PlayerBotSpec::IsDps(bot), PlayerBotSpec::IsTank(bot), PlayerBotSpec::IsRanged(bot), beacon && AI_VALUE(Unit*, "current target") != beacon);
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

bool MtFrostTrigger::IsActive()
{
    Unit* boss = bot->FindNearestCreature(MTShared::SHAFFAR, 100.0f, true);
    return boss && TbcOutlandPolicy::RetreatFrost(PlayerBotSpec::IsRanged(bot), boss->IsInCombat(), bot->GetDistance2d(boss), FrostRadius());
}
