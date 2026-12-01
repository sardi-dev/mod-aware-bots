/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

// Sha of Fear (boss_sha_of_fear.cpp), the terrace phase: Breath of Fear and the Wall of Light, Ominous Cackle and the
// outer shrines, Thrash.

#include "ToESActions.h"

#include "Playerbots.h"
#include "ToESShared.h"

using namespace ToESPolicy;

bool ToESBreathWallAction::Execute(Event /*event*/)
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.sha || !scene.pureLight)
        return false;

    Point const spot = WallSpot(ToES::PointOf(scene.pureLight), ToES::PointOf(scene.sha));
    return MoveTo(MAP_ID, spot.x, spot.y, scene.pureLight->GetPositionZ(), false, false, false, false,
                  MovementPriority::MOVEMENT_FORCED);
}

bool ToESLightKeeperAction::Execute(Event /*event*/)
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    return scene.pureLight &&
           MoveTo(scene.pureLight, LIGHT_KEEPER_RADIUS - 0.5f, MovementPriority::MOVEMENT_COMBAT);
}

bool ToESShrineBowmanAction::Execute(Event /*event*/)
{
    Unit* bowman = ToES::AttackableBowman(ToES::Scan(botAI), bot);
    return bowman && Attack(bowman);
}

// The click the client sends within interaction range; the shrine's return point carries the aura 120216 once the
// crossbowman is dead (npc_sha_of_fear_bowman).
bool ToESShrineReturnAction::Execute(Event /*event*/)
{
    Unit* point = ToES::UsableReturnPoint(ToES::Scan(botAI), bot);
    if (!point)
        return false;

    if (!point->IsWithinDistInMap(bot, INTERACTION_DISTANCE))
        return MoveTo(point, std::max(INTERACTION_DISTANCE - 1.0f, 0.0f), MovementPriority::MOVEMENT_COMBAT);

    return point->HandleSpellClick(bot);
}

bool ToESThrashAction::Execute(Event /*event*/)
{
    char const* spell = ToES::CastableName(botAI, ToES::THRASH_DEFENSIVE_NAMES, ToES::THRASH_DEFENSIVE_NAME_COUNT, bot);
    return spell && botAI->CastSpell(spell, bot);
}
