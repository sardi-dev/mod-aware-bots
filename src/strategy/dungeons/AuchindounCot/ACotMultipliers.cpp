#include "ACotMultipliers.h"
#include "ACotShared.h"
#include "AiObjectContext.h"
#include "TbcAuchindounCotPolicy.h"
#include "AttackActions.h"
#include "GenericSpellActions.h"
#include "Playerbots.h"
#include "SpellMgr.h"

float ACotProtectionMultiplier::GetValue(Action* action)
{
    bool harmful = dynamic_cast<AttackAction*>(action) != nullptr;
    if (CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action))
    {
        uint32 id = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", cast->getSpell())->Get();
        SpellInfo const* info = sSpellMgr->GetSpellInfo(id);
        harmful = info && !info->IsPositive();
    }
    return TbcAuchindounCotPolicy::BlockHarm(ACot::Protected(harmful ? action->GetTarget() : nullptr), harmful) ? 0.0f : 1.0f;
}
