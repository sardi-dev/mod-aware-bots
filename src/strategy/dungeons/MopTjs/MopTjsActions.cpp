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
    // FindMap, not GetMap: a member in a far teleport has no map to ask (GetMap asserts on it).
    bool const tankKnown = tank && tank != bot && tank->IsInWorld() && tank->IsAlive() && tank->FindMap() == bot->FindMap();
    return MopTjsPolicy::OpenerMayAttack(PlayerBotSpec::IsTank(bot), add->GetVictim() != nullptr, tankKnown,
                                         tankKnown && tank->IsWithinMeleeRange(add),
                                         ai ? MopTjsState::ApproachAgeMs(ai->tjs, uint64(add->GetGUID()), getMSTime()) : 0);
}

MopTjsPolicy::HopResult MopTjsAttackLivingWaterAction::StraightApproach(Unit* add, bool ranged)
{
    using Result = MopTjsPolicy::HopResult;
    PlayerbotAI* ai = GET_PLAYERBOT_AI(bot);
    Map* map = bot->GetMap();
    // A water stands where it spawned; a droplet runs, so a hop at it only measures a moving target. A rooted, stunned or
    // casting bot is not moved by a hop either.
    if (!ai || !map || add->GetEntry() != MopTjs::NPC_CORRUPT_LIVING_WATER || bot->GetVehicle() || bot->IsFlying() ||
        !IsMovingAllowed())
        return Result::NotApplicable;

    float const before = bot->GetExactDist2d(add);
    int const stage = MopTjsPolicy::HopStage(ranged, ai->tjs.approach.hops, before);
    if (stage < 0)
        return Result::Exhausted;
    float const stop = MopTjsPolicy::HopStopYards(ranged, stage);

    float x = 0.0f;
    float y = 0.0f;
    if (!MopTjsPolicy::HopPoint(bot->GetPositionX(), bot->GetPositionY(), add->GetPositionX(), add->GetPositionY(), stop, x, y))
        return Result::Exhausted;

    // The ground at the landing must be where the line from the bot to the add puts it. There is no fall back to the add's
    // level: over the pool or a drop the bot would hover, since a spline has no gravity.
    float const landingToBot = std::hypot(x - bot->GetPositionX(), y - bot->GetPositionY());
    float const landingToAdd = std::hypot(x - add->GetPositionX(), y - add->GetPositionY());
    float const expectedZ = MopTjsPolicy::ExpectedHopZ(bot->GetPositionZ(), add->GetPositionZ(), before, landingToBot);
    float const ground = map->GetHeight(x, y, expectedZ + MopTjs::HOP_GROUND_SEARCH_UP);
    if (!MopTjsPolicy::GroundFitsHop(ground > INVALID_HEIGHT, ground, expectedZ, landingToAdd))
        return Result::Refused;
    float const z = ground;

    // Not into the pool (a landing in the liquid where the add's own spot is dry).
    auto wet = [&](float px, float py, float pz)
    {
        return (map->getLiquidStatus(px, py, pz, MAP_ALL_LIQUIDS) & (LIQUID_MAP_IN_WATER | LIQUID_MAP_UNDER_WATER)) != 0;
    };
    if (MopTjsPolicy::LandsInWater(wet(x, y, z), wet(add->GetPositionX(), add->GetPositionY(), add->GetPositionZ())))
        return Result::Refused;

    // MovePoint has no collision: the line must be in sight at chest height (no pillar or rim in the way).
    float const sight = MopTjs::HOP_SIGHT_HEIGHT;
    if (!map->isInLineOfSight(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ() + sight, x, y, z + sight,
                              bot->GetPhaseMask(), VMAP::ModelIgnoreFlags::Nothing))
        return Result::Refused;

    // The way there: ground under each of four points (a hop must not float across the pool) and no live hazard (Sha
    // Residue where the last water died, a Hydrolance lane) at any of them, the landing included.
    DungeonHazards const hazards(bot);
    constexpr int SAMPLES = 4;
    for (int i = 1; i <= SAMPLES; ++i)
    {
        float const t = float(i) / SAMPLES;
        float const sx = bot->GetPositionX() + (x - bot->GetPositionX()) * t;
        float const sy = bot->GetPositionY() + (y - bot->GetPositionY()) * t;
        if (hazards.Any() && hazards.Blocks(sx, sy, MopTjs::SAFE_CLEARANCE))
            return Result::Refused;
        float const sampleZ = MopTjsPolicy::ExpectedHopZ(bot->GetPositionZ(), add->GetPositionZ(), before, landingToBot * t);
        float const sampleGround = map->GetHeight(sx, sy, sampleZ + MopTjs::HOP_GROUND_SEARCH_UP);
        // The loose tolerance applies on the way (the landing itself was tested above).
        if (!MopTjsPolicy::GroundFitsHop(sampleGround > INVALID_HEIGHT, sampleGround, sampleZ,
                                         MopTjsPolicy::HOP_NEAR_ADD_YARDS + 1.0f))
            return Result::Refused;
    }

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
                    stage + 1, x, y, z, landingToAdd);
    return Result::Hopped;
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
        MopTjsPolicy::HopResult const hop = StraightApproach(water, ranged);
        if (hop == MopTjsPolicy::HopResult::Hopped)
            return true;
        // No hop left or none that is safe: the add goes behind the others for a while, instead of the endless walk to the
        // end of a partial path (ReachCombatTo accepts an incomplete path). A droplet, or a bot that cannot move for a
        // moment, has hops left: its walk by path goes on below.
        if (MopTjsPolicy::ShelveAfterStall(hop))
        {
            MopTjs::NoteAddUnreachable(bot, water);
            MopTjs::NoteLivingWaterState(bot, "the walk by path got nowhere and no straight hop is left or safe");
            return false;
        }
    }

    // BT-874: by path, not along the straight line to the add: the fountains stand on platforms round a pool, and the
    // straight step ended over the pool, where MoveTo had no ground (build 77: three bots stood at the first fountain
    // for five minutes with the second water alive).
    float const dist = ranged ? MopTjs::LIVING_WATER_RANGED_DIST : 2.0f;
    if (ReachCombatTo(water, dist))
        return true;

    // The path refused it at once: the hop is the only way left.
    if (StraightApproach(water, ranged) == MopTjsPolicy::HopResult::Hopped)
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
