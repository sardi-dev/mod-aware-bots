#include "MTMultipliers.h"
#include "MTShared.h"
#include "TbcOutlandPolicy.h"
#include "AttackActions.h"
#include "GenericSpellActions.h"
#include "Playerbots.h"

float MtShellMultiplier::GetValue(Action* action)
{
    bool const targetedAction = dynamic_cast<AttackAction*>(action) || dynamic_cast<CastSpellAction*>(action);
    Unit* target = targetedAction ? action->GetTarget() : nullptr;
    bool const protectedTarget = target && TbcOutlandPolicy::StopShell(target->GetEntry() == MTShared::PANDEMONIUS, target->HasAura(MTShared::DARK_SHELL) || target->HasAura(MTShared::DARK_SHELL_H));
    return TbcOutlandPolicy::BlockTargetedAction(protectedTarget, targetedAction) ? 0.0f : 1.0f;
}
