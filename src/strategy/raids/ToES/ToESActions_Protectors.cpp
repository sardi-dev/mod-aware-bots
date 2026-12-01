/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

// Protectors of the Endless (boss_protectors_of_the_endless.cpp): Kaolan, Regail and Asani fight together; the death of
// one heals the others in full, so the kill order and the care for each add matter.

#include "ToESActions.h"

#include "Playerbots.h"
#include "ToESShared.h"

using namespace ToESPolicy;

bool ToESProtectorOrderAction::Execute(Event /*event*/)
{
    Unit* target = ToES::WantedProtector(ToES::Scan(botAI));
    return target && Attack(target);
}

bool ToESCorruptedWatersAction::Execute(Event /*event*/)
{
    Unit* waters = ToES::WantedCorruptedWaters(ToES::Scan(botAI));
    return waters && Attack(waters);
}

bool ToESWatersStandAction::Execute(Event /*event*/)
{
    Unit* waters = ToES::WantedCorruptedWaters(ToES::Scan(botAI));
    return waters && MoveNear(waters, WATERS_STAND_TARGET, MovementPriority::MOVEMENT_COMBAT);
}

bool ToESCleansingWatersAction::Execute(Event /*event*/)
{
    Unit* buffed = ToES::BuffedProtector(ToES::Scan(botAI));
    if (!buffed)
        return false;

    char const* spell = ToES::CastableName(botAI, ToES::ENEMY_DISPEL_NAMES, ToES::ENEMY_DISPEL_NAME_COUNT, buffed);
    if (!spell || !ToES::ClaimDispelTurn(bot, ToES::DispelTurn::CleansingWaters))
        return false;

    return botAI->CastSpell(spell, buffed);
}

bool ToESLightningPrisonAction::Execute(Event /*event*/)
{
    Player* stunned = ToES::StunnedMember(bot);
    if (!stunned)
        return false;

    char const* spell =
        ToES::CastableName(botAI, ToES::FRIENDLY_CLEANSE_NAMES, ToES::FRIENDLY_CLEANSE_NAME_COUNT, stunned);
    if (!spell || !ToES::ClaimDispelTurn(bot, ToES::DispelTurn::LightningPrison))
        return false;

    return botAI->CastSpell(spell, stunned);
}

bool ToESDefiledGroundAction::Execute(Event /*event*/)
{
    Unit* ground = ToES::NearestDefiledGround(ToES::Scan(botAI), bot);
    if (!ground)
        return false;

    float const missing = DEFILED_GROUND_RADIUS + DEFILED_GROUND_MARGIN - bot->GetExactDist2d(ground);
    return MoveAway(ground, missing + 1.0f);
}
