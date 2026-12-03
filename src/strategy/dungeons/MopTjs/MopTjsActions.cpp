/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// MopTjs actions (epic #373, issue #651).

#include "MopTjsActions.h"
#include "DungeonHazards.h"
#include "EncounterHelpers.h"
#include "MopTjsShared.h"
#include "Playerbots.h"
#include "LastMovementValue.h"
#include "Log.h"
#include "MotionMaster.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>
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

bool MopTjsAttackLivingWaterAction::OpenerMayAttack(Unit* add)
{
    PlayerbotAI* ai = GET_PLAYERBOT_AI(bot);
    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    bool const tankKnown = tank && tank != bot && tank->IsAlive() && tank->GetMap() == bot->GetMap();
    return MopTjsPolicy::OpenerMayAttack(PlayerBotSpec::IsTank(bot), add->GetVictim() != nullptr, tankKnown,
                                         tankKnown && tank->IsWithinMeleeRange(add),
                                         ai ? MopTjsState::ApproachAgeMs(ai->tjs, uint64(add->GetGUID()), getMSTime()) : 0);
}

bool MopTjsAttackLivingWaterAction::StraightApproach(Unit* add, bool ranged)
{
    PlayerbotAI* ai = GET_PLAYERBOT_AI(bot);
    Map* map = bot->GetMap();
    if (!ai || !map || bot->GetVehicle() || bot->IsFlying())
        return false;

    float const before = bot->GetExactDist2d(add);
    int const stage = MopTjsPolicy::HopStage(ranged, ai->tjs.approach.hops, before);
    if (stage < 0)
        return false;
    float const stop = MopTjsPolicy::HopStopYards(ranged, stage);

    float x = 0.0f;
    float y = 0.0f;
    if (!MopTjsPolicy::HopPoint(bot->GetPositionX(), bot->GetPositionY(), add->GetPositionX(), add->GetPositionY(), stop, x, y))
        return false;

    // The add's own level: the platform it stands on, not the pool floor or the walkway under the line.
    float z = map->GetHeight(x, y, add->GetPositionZ() + MopTjs::HOP_GROUND_SEARCH_UP);
    if (z <= INVALID_HEIGHT || std::fabs(z - add->GetPositionZ()) > MopTjs::HOP_GROUND_MAX_DZ)
        z = add->GetPositionZ();

    // The end of the hop must not be a live hazard (Sha Residue where the last water died, a Hydrolance lane).
    DungeonHazards const hazards(bot);
    if (hazards.Blocks(x, y, MopTjs::SAFE_CLEARANCE))
        return false;

    if (bot->IsSitState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);
    bot->GetMotionMaster()->Clear();
    bot->GetMotionMaster()->MovePoint(0, x, y, z, false);
    float const delay = std::min(float(sPlayerbotAIConfig->maxWaitForMove), 1000.0f * MoveDelay(bot->GetExactDist(x, y, z)));
    AI_VALUE(LastMovement&, "last movement").Set(bot->GetMapId(), x, y, z, bot->GetOrientation(), delay,
                                                 MovementPriority::MOVEMENT_COMBAT);
    uint32 const now = getMSTime();
    MopTjsState::ApproachHopped(ai->tjs, stage, before, now);
    if (MopTjsState::NoteDue(ai->tjs, now))
        SF_LOG_INFO("playerbots", "[TJS] %s walks straight to %s (entry %u) at %.1f yd, stage %d to %.1f %.1f %.1f, %.1f yd short of it: "
                    "the walk by path got nowhere", bot->GetName().c_str(), add->GetName().c_str(), add->GetEntry(), before,
                    stage + 1, x, y, z, stop);
    return true;
}

bool MopTjsAttackLivingWaterAction::Execute(Event /*event*/)
{
    Unit* water = MopTjs::FindLivingWater(bot);
    if (!water)
        return false;

    PlayerbotAI* ai = GET_PLAYERBOT_AI(bot);
    bool const ranged = PlayerBotSpec::IsRanged(bot);
    uint64 const guid = uint64(water->GetGUID());

    if (MopTjs::InAttackRangeOf(bot, water))
    {
        if (AI_VALUE(Unit*, "current target") == water)
        {
            if (ai)
                MopTjsState::ApproachEnded(ai->tjs);
            return false;
        }
        // An add that evaded stands idle and chases whoever hits it first, out of its reach that is another evade. The
        // record keeps the time since the bot went for it, which bounds the wait.
        if (ai)
            MopTjsState::ApproachStalled(ai->tjs, guid, bot->GetExactDist2d(water), getMSTime());
        if (!OpenerMayAttack(water))
            return false;
        if (ai)
            MopTjsState::ApproachEnded(ai->tjs);
        return Attack(water);
    }

    if (IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT) || MopTjs::LivingWaterWalkBackedOff(bot))
        return false;

    // BT-899: five bots that stand still 20 yd from an add are no progress. The record starts here and a walk that
    // brings the bot no nearer for a few seconds is replaced by the straight hop.
    bool const stalled = ai && MopTjsState::ApproachStalled(ai->tjs, guid, bot->GetExactDist2d(water), getMSTime());
    if (stalled)
    {
        if (StraightApproach(water, ranged))
            return true;
    }

    // BT-874: by path, not along the straight line to the add: the fountains stand on platforms round a pool, and the
    // straight step ended over the pool, where MoveTo had no ground (build 77: three bots stood at the first fountain
    // for five minutes with the second water alive).
    float const dist = ranged ? MopTjs::LIVING_WATER_RANGED_DIST : 2.0f;
    if (ReachCombatTo(water, dist))
        return true;

    // The path refused it at once: the hop is the only way left.
    if (StraightApproach(water, ranged))
        return true;

    MopTjs::NoteAddUnreachable(bot, water);
    std::string const text = std::string("the walk to ") + water->GetName() + " was refused: " + ReachFailure();
    MopTjs::NoteLivingWaterState(bot, text.c_str());
    return false;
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
