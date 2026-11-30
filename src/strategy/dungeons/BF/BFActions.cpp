#include "BFActions.h"
#include "BFShared.h"
#include "Spell.h"
#include "SpellMgr.h"
#include <algorithm>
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

float BFShared::CloudRadius()
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(POISON);
    float radius = 0.0f;
    if (info)
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            radius = std::max(radius, info->Effects[i].CalcRadius());
    return radius;
}

Unit* BFShared::NearbyCloud(Player* bot)
{
    return bot->FindNearestCreature(POISON_CLOUD, TbcOutlandPolicy::CloudSafeDistance(CloudRadius()) + 1.0f, true);
}

bool BfCloudAction::Execute(Event)
{
    Unit* cloud = BFShared::NearbyCloud(bot);
    float const radius = BFShared::CloudRadius();
    if (!cloud || !TbcOutlandPolicy::LeavePoisonCloud(bot->GetExactDist2d(cloud), radius))
        return false;
    bot->CastStop();
    // Give the boss room to follow the tank clear of the cloud as well.
    float const followRoom = PlayerBotSpec::IsTank(bot) ? 6.0f : 1.0f;
    return MoveAway(cloud, TbcOutlandPolicy::CloudSafeDistance(radius) - bot->GetExactDist2d(cloud) + followRoom);
}
