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
    bool const targetedAction = dynamic_cast<AttackAction*>(action) || dynamic_cast<CastSpellAction*>(action);
    Unit* target = targetedAction ? action->GetTarget() : nullptr;
    bool const protectedTarget = target && TbcOutlandPolicy::AvoidDominatedAlly(target->GetTypeId() == TYPEID_PLAYER, target->HasAura(BFShared::DOMINATION));
    return TbcOutlandPolicy::BlockTargetedAction(protectedTarget, targetedAction) ? 0.0f : 1.0f;
}

float BfNovaMultiplier::GetValue(Action* action)
{
    if (dynamic_cast<BfNovaAction*>(action))
        return 1.0f;
    if (!dynamic_cast<MovementAction*>(action) && !dynamic_cast<CastReachTargetSpellAction*>(action))
        return 1.0f;
    Unit* boss = bot->FindNearestCreature(BFShared::KELIDAN, 100.0f, true);
    return boss && TbcOutlandPolicy::RetreatNova(boss->HasAura(BFShared::BURNING_NOVA), 0.0f) ? 0.0f : 1.0f;
}
