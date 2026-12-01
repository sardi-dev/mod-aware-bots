/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

// Tsulong (boss_tsulong.cpp): night, with the Sunbeams that clear Dread Shadows, and day, when the members heal him
// and hold off the Embodied Terror and the Unstable Sha.

#include "ToESActions.h"

#include "Playerbots.h"
#include "ToESShared.h"

using namespace ToESPolicy;

bool ToESSunbeamEnterAction::Execute(Event /*event*/)
{
    Unit* beam = ToES::NearestSunbeam(ToES::Scan(botAI), bot);
    return beam && MoveNear(beam, BeamStandDistance(ToES::BeamScale(beam)), MovementPriority::MOVEMENT_FORCED);
}

bool ToESSunbeamLeaveAction::Execute(Event /*event*/)
{
    Unit* beam = ToES::NearestSunbeam(ToES::Scan(botAI), bot);
    if (!beam)
        return false;

    float const missing = ToES::BeamScale(beam) + BEAM_LEAVE_MARGIN - bot->GetExactDist2d(beam);
    return MoveAway(beam, missing + 1.0f);
}

bool ToESUnstableShaAction::Execute(Event /*event*/)
{
    Unit* sha = ToES::WantedUnstableSha(ToES::Scan(botAI));
    return sha && Attack(sha);
}

bool ToESTerrorKillAction::Execute(Event /*event*/)
{
    Unit* target = ToES::WantedTerrorTarget(ToES::Scan(botAI), bot);
    return target && Attack(target);
}

bool ToESTerrorTankAction::Execute(Event /*event*/)
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    Unit* terror = ToES::AttackableTerror(scene, bot);
    if (!terror)
        return false;

    if (terror->GetVictim() != bot)
    {
        // A taunt only when somebody else holds it: a fresh Terror has no victim yet
        if (terror->GetVictim() && ToES::Taunt(botAI, terror))
            return true;
        return Attack(terror);
    }

    // Tsulong can die (or leave the scan) while a Terror still lives: no spot to walk it to then
    if (!scene.tsulong)
        return Attack(terror);

    Point const spot = ToES::TerrorSpot(scene);
    return MoveTo(MAP_ID, spot.x, spot.y, scene.tsulong->GetPositionZ(), false, false, false, false,
                  MovementPriority::MOVEMENT_COMBAT);
}

bool ToESDayStandAction::Execute(Event /*event*/)
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.tsulong)
        return false;

    Point const spot = ToES::FrontSpot(scene);
    return MoveTo(MAP_ID, spot.x, spot.y, scene.tsulong->GetPositionZ(), false, false, false, false,
                  MovementPriority::MOVEMENT_COMBAT);
}

bool ToESDayHealAction::Execute(Event /*event*/)
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.tsulong)
        return false;

    char const* spell = ToES::CastableName(botAI, ToES::DAY_HEAL_NAMES, ToES::DAY_HEAL_NAME_COUNT, scene.tsulong);
    return spell && botAI->CastSpell(spell, scene.tsulong);
}
