/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// MopTjs actions (epic #373, issue #651).

#include "MopTjsActions.h"
#include "MopTjsShared.h"
#include "Playerbots.h"
#include "LastMovementValue.h"
#include "Log.h"
#include "MotionMaster.h"
#include "Timer.h"
#include <algorithm>
#include <string>
#include <vector>

void MopTjsAvoidAction::Note(char const* what, unsigned hazards, float x, float y, float z)
{
    constexpr uint32 NOTE_MS = 4000;
    uint32 const now = getMSTime();
    if (lastNoteMs && now - lastNoteMs < NOTE_MS)
        return;
    lastNoteMs = now ? now : 1;
    SF_LOG_INFO("playerbots", "[TJS] %s stands in a hazard (%u shapes) at %.1f %.1f %.1f, safe spot %.1f %.1f %.1f: %s",
                bot->GetName().c_str(), hazards, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, z, what);
}

bool MopTjsAvoidAction::Execute(Event /*event*/)
{
    if (IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT))
        return false;

    std::vector<MopTjs::Hazard> hazards;
    MopTjs::CollectHazards(bot, hazards);
    if (hazards.empty() ||
        !MopTjs::InAnyHazard(hazards, bot->GetPositionX(), bot->GetPositionY(), MopTjs::DANGER_GRACE))
    {
        return false;
    }

    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    if (!MopTjs::FindSafePoint(bot, hazards, x, y, z))
    {
        MopTjs::NoteAvoidFailed(bot);
        Note("no safe point found", unsigned(hazards.size()), x, y, z);
        return false;
    }

    if (MoveTo(bot->GetMapId(), x, y, z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false))
    {
        Note("walking", unsigned(hazards.size()), x, y, z);
        return true;
    }

    // BT-860: the checked step itself, when only MoveTo's own path test refused it.
    std::string const refusal = MoveRefusal();
    if (MopTjsPolicy::RefusalAllowsDirectStep(refusal))
    {
        bot->GetMotionMaster()->Clear();
        bot->GetMotionMaster()->MovePoint(0, x, y, z, false);
        float const delay = std::min(float(sPlayerbotAIConfig->maxWaitForMove),
                                     1000.0f * MoveDelay(bot->GetExactDist(x, y, z)));
        AI_VALUE(LastMovement&, "last movement").Set(bot->GetMapId(), x, y, z, bot->GetOrientation(), delay,
                                                     MovementPriority::MOVEMENT_COMBAT);
        Note("walking (the checked step, the path test refused it)", unsigned(hazards.size()), x, y, z);
        return true;
    }

    MopTjs::NoteAvoidFailed(bot);
    std::string const text = "refused: " + refusal;
    Note(text.c_str(), unsigned(hazards.size()), x, y, z);
    return false;
}

bool MopTjsAttackLivingWaterAction::Execute(Event /*event*/)
{
    Unit* water = MopTjs::FindLivingWater(bot);
    if (!water)
        return false;

    if (!bot->IsWithinLOSInMap(water))
    {
        if (IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT) || MopTjs::LivingWaterWalkBackedOff(bot))
            return false;

        // BT-874: by path, not along the straight line to the add: the fountains stand on platforms round a pool, and the
        // straight step ended over the pool, where MoveTo had no ground (build 77: three bots stood at the first fountain
        // for five minutes with the second water alive).
        float const dist = PlayerBotSpec::IsRanged(bot) ? MopTjs::LIVING_WATER_RANGED_DIST : 2.0f;
        if (ReachCombatTo(water, dist))
            return true;

        MopTjs::NoteAddUnreachable(bot, water);
        std::string const text = std::string("the walk to ") + water->GetName() + " was refused: " + ReachFailure();
        MopTjs::NoteLivingWaterState(bot, text.c_str());
        return false;
    }

    if (AI_VALUE(Unit*, "current target") == water)
        return false;

    return Attack(water);
}

bool MopTjsAttackLorewalkerAction::Execute(Event /*event*/)
{
    Unit* enemy = MopTjs::FindLorewalkerTarget(bot);
    if (!enemy || AI_VALUE(Unit*, "current target") == enemy)
        return false;

    if (!bot->IsWithinLOSInMap(enemy))
    {
        if (IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT))
            return false;

        float const dist = PlayerBotSpec::IsRanged(bot) ? MopTjs::LIVING_WATER_RANGED_DIST : 2.0f;
        return MoveTo(enemy, dist, MovementPriority::MOVEMENT_COMBAT);
    }

    return Attack(enemy);
}

bool MopTjsAttackFigmentAction::Execute(Event /*event*/)
{
    Unit* figment = MopTjs::FindFigment(bot, AI_VALUE(Unit*, "current target"));
    if (!figment || AI_VALUE(Unit*, "current target") == figment)
        return false;

    if (!bot->IsWithinLOSInMap(figment))
    {
        if (IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT))
            return false;

        float const dist = PlayerBotSpec::IsRanged(bot) ? MopTjs::LIVING_WATER_RANGED_DIST : 2.0f;
        return MoveTo(figment, dist, MovementPriority::MOVEMENT_COMBAT);
    }

    return Attack(figment);
}
