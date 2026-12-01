/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "ToESMultipliers.h"

#include "ChooseTargetActions.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include "ToESShared.h"

using namespace ToESPolicy;

namespace
{
// The stock movements that take a bot away from a fight
bool IsRetreatMovement(Action* action)
{
    return dynamic_cast<AvoidAoeAction*>(action) || dynamic_cast<MoveFromGroupAction*>(action) ||
           dynamic_cast<RunAwayAction*>(action) || dynamic_cast<FleeAction*>(action) ||
           dynamic_cast<FleeWithPetAction*>(action) || dynamic_cast<MoveOutOfEnemyContactAction*>(action) ||
           dynamic_cast<MoveOutOfCollisionAction*>(action) || dynamic_cast<MoveAwayFromCreatureAction*>(action) ||
           dynamic_cast<MoveAwayFromPlayerWithDebuffAction*>(action) ||
           dynamic_cast<CombatFormationMoveAction*>(action);
}

bool IsProtector(Unit const* unit)
{
    if (!unit)
        return false;

    unsigned const entry = unit->GetEntry();
    return entry == NPC_KAOLAN || entry == NPC_REGAIL || entry == NPC_ASANI;
}

// Living protectors within the reach of an area spell aimed at the point
unsigned ProtectorsNear(ToES::Scene const& scene, WorldObject const* aim)
{
    unsigned count = 0;
    for (Unit* protector : {scene.kaolan, scene.regail, scene.asani})
        if (protector && protector->GetExactDist2d(aim) <= AREA_SPELL_REACH)
            ++count;
    return count;
}

bool SomeProtectorLow(ToES::Scene const& scene)
{
    for (Unit* protector : {scene.kaolan, scene.regail, scene.asani})
        if (protector && protector->GetHealthPct() < PROTECTOR_LOW_PCT)
            return true;
    return false;
}
}  // namespace

float ToESFocusMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<DpsAssistAction*>(action) || !ToES::IsDamageDealer(bot))
        return 1.0f;

    return HoldFocus(true, ToES::HasFocusTarget(ToES::Scan(botAI), bot)) ? 0.0f : 1.0f;
}

float ToESProtectorAoeMultiplier::GetValue(Action* action)
{
    ToES::ActionKind const kind = ToES::KindOf(botAI, action);
    if (!kind.harmful || !kind.area)
        return 1.0f;

    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.ProtectorsEngaged())
        return 1.0f;

    // A spell centred on the bot reaches what stands around the bot; one aimed at a unit reaches what stands around it
    Unit* aim = action->GetTarget();
    unsigned const reach = ProtectorsNear(scene, aim ? aim : bot);
    return BlockProtectorAoe(true, SomeProtectorLow(scene), reach) ? 0.0f : 1.0f;
}

float ToESPrisonDispelOrderMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<CurePartyMemberAction*>(action))
        return 1.0f;

    Unit* target = action->GetTarget();
    if (!target || !target->HasAura(SPELL_LIGHTNING_PRISON))
        return 1.0f;

    return BlockPrisonDispel(true, ToES::SomeoneNeedsHeal(bot)) ? 0.0f : 1.0f;
}

float ToESDayHarmMultiplier::GetValue(Action* action)
{
    ToES::ActionKind const kind = ToES::KindOf(botAI, action);
    if (!kind.harmful)
        return 1.0f;

    Unit* target = action->GetTarget();
    bool const dayTsulong = target && target->GetEntry() == NPC_TSULONG && target->HasAura(SPELL_GOLD_ACTIVE);
    return BlockDayHarm(dayTsulong, true) ? 0.0f : 1.0f;
}

float ToESHiddenLeiShiMultiplier::GetValue(Action* action)
{
    ToES::ActionKind const kind = ToES::KindOf(botAI, action);
    if (!kind.harmful)
        return 1.0f;

    Unit* target = action->GetTarget();
    bool const hiddenLeiShi = target && target->GetEntry() == NPC_LEI_SHI && target->HasAura(SPELL_HIDE);
    if (!hiddenLeiShi)
        return 1.0f;

    return BlockHiddenHarm(true, true, kind.area, SeesHideClues(bot->GetExactDist2d(target))) ? 0.0f : 1.0f;
}

float ToESGetAwayMultiplier::GetValue(Action* action)
{
    if (!IsRetreatMovement(action))
        return 1.0f;

    ToES::Scene const& scene = ToES::Scan(botAI);
    return ToES::LeiShiHasAura(scene, SPELL_GET_AWAY) ? 0.0f : 1.0f;
}
