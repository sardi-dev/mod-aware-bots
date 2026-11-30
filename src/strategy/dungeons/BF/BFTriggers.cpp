#include "BFTriggers.h"
#include "BFShared.h"
#include "Spell.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "TbcOutlandPolicy.h"
#include "EncounterHelpers.h"

bool BfNovaTrigger::IsActive()
{
    Unit* boss = bot->FindNearestCreature(BFShared::KELIDAN, 100.0f, true);
    return boss && TbcOutlandPolicy::RetreatNova(PlayerBotSpec::IsTank(bot), boss->HasAura(BFShared::BURNING_NOVA), bot->GetDistance2d(boss));
}

bool BfDominationTrigger::IsActive()
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !TbcOutlandPolicy::AvoidDominatedAlly(target->GetTypeId() == TYPEID_PLAYER, target->HasAura(BFShared::DOMINATION)))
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

bool BfSpreadTrigger::IsActive()
{
    Unit* boss = bot->FindNearestCreature(BFShared::BROGGOK, 80.0f, true);
    return TbcOutlandPolicy::Spread(PlayerBotSpec::IsRanged(bot), boss && boss->IsInCombat(), EncounterHelpers::GetNearestPlayerInRadius(bot, TbcOutlandPolicy::SpreadDistance));
}

bool BfCloudTrigger::IsActive()
{
    Unit* cloud = BFShared::NearbyCloud(bot);
    return cloud && TbcOutlandPolicy::LeavePoisonCloud(bot->GetExactDist2d(cloud), BFShared::CloudRadius());
}
