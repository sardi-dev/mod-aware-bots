#include "BFMultipliers.h"
#include "BFShared.h"
#include "BFActions.h"
#include "PlayerbotSpec.h"
#include "ReachTargetActions.h"
#include "TbcOutlandPolicy.h"
#include "AttackActions.h"
#include "GenericSpellActions.h"
#include "Playerbots.h"

float BfDominationMultiplier::GetValue(Action* action)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !TbcOutlandPolicy::AvoidDominatedAlly(target->GetTypeId() == TYPEID_PLAYER, target->HasAura(BFShared::DOMINATION)))
        return 1.0f;
    bool const attack = dynamic_cast<AttackAction*>(action) || (dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<CastHealingSpellAction*>(action) && !dynamic_cast<CastBuffSpellAction*>(action));
    return attack ? 0.0f : 1.0f;
}

float BfNovaMultiplier::GetValue(Action* action)
{
    if (dynamic_cast<BfNovaAction*>(action))
        return 1.0f;
    if (!dynamic_cast<MovementAction*>(action) && !dynamic_cast<CastReachTargetSpellAction*>(action))
        return 1.0f;
    Unit* boss = bot->FindNearestCreature(BFShared::KELIDAN, 100.0f, true);
    return boss && TbcOutlandPolicy::RetreatNova(PlayerBotSpec::IsTank(bot), boss->HasAura(BFShared::BURNING_NOVA), 0.0f) ? 0.0f : 1.0f;
}
