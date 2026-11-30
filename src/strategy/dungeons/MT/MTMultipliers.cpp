#include "MTMultipliers.h"
#include "MTShared.h"
#include "TbcOutlandPolicy.h"
#include "AttackActions.h"
#include "GenericSpellActions.h"
#include "Playerbots.h"

float MtShellMultiplier::GetValue(Action* action)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !TbcOutlandPolicy::StopShell(target->GetEntry() == MTShared::PANDEMONIUS, target->HasAura(MTShared::DARK_SHELL) || target->HasAura(MTShared::DARK_SHELL_H)))
        return 1.0f;
    bool const attack = dynamic_cast<AttackAction*>(action) || (dynamic_cast<CastSpellAction*>(action) && !dynamic_cast<CastHealingSpellAction*>(action) && !dynamic_cast<CastBuffSpellAction*>(action));
    return attack ? 0.0f : 1.0f;
}
