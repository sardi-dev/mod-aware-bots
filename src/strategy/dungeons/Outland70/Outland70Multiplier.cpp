#include "Outland70Multiplier.h"
#include "Outland70Shared.h"
#include "TbcOutland70Policy.h"
#include "AiObjectContext.h"
#include "AttackActions.h"
#include "GenericSpellActions.h"
#include "Playerbots.h"
#include "SpellMgr.h"
float Outland70Multiplier::GetValue(Action* action)
{
    bool harmful = dynamic_cast<AttackAction*>(action) != nullptr;
    if (CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action))
    {
        uint32 id = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", cast->getSpell())->Get();
        SpellInfo const* info = sSpellMgr->GetSpellInfo(id);
        harmful = info && !info->IsPositive();
    }
    return TbcOutland70Policy::BlockHarm(Outland70::Protected(harmful ? action->GetTarget() : nullptr), harmful) ? 0.0f : 1.0f;
}
