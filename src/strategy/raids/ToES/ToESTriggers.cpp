/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "ToESTriggers.h"

#include <algorithm>

#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "RaidRoles.h"
#include "ToESShared.h"

using namespace ToESPolicy;

namespace
{
unsigned EntryOf(Unit const* unit)
{
    return unit ? unit->GetEntry() : 0;
}

float DistanceTo(Player* bot, Unit const* unit)
{
    return bot->GetExactDist2d(unit);
}

float EnergyPct(Unit* unit)
{
    uint32 const maxEnergy = unit->GetMaxPower(POWER_ENERGY);
    return maxEnergy ? 100.0f * unit->GetPower(POWER_ENERGY) / maxEnergy : 0.0f;
}
}  // namespace

// --- Protectors of the Endless -------------------------------------------------------------------------------------

bool ToESProtectorOrderTrigger::IsActive()
{
    if (!ToES::IsDamageDealer(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.ProtectorsEngaged())
        return false;

    Unit* wanted = ToES::WantedProtector(scene);
    Unit* current = AI_VALUE(Unit*, "current target");
    bool const watersUp = ToES::WantedCorruptedWaters(scene) != nullptr;
    return FocusProtector(true, EntryOf(wanted), EntryOf(current), watersUp);
}

bool ToESCorruptedWatersTrigger::IsActive()
{
    if (!ToES::IsDamageDealer(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.ProtectorsEngaged())
        return false;

    Unit* waters = ToES::WantedCorruptedWaters(scene);
    Unit* current = AI_VALUE(Unit*, "current target");
    return FocusCorruptedWaters(true, waters != nullptr, waters && waters == current);
}

bool ToESWatersStandTrigger::IsActive()
{
    if (!ToES::IsDamageDealer(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    Unit* waters = ToES::WantedCorruptedWaters(scene);
    return waters && scene.ProtectorsEngaged() && StandByWaters(true, true, DistanceTo(bot, waters));
}

bool ToESCleansingWatersTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    Unit* buffed = ToES::BuffedProtector(scene);
    if (!buffed || !scene.ProtectorsEngaged())
        return false;

    bool const canDispel =
        ToES::CastableName(botAI, ToES::ENEMY_DISPEL_NAMES, ToES::ENEMY_DISPEL_NAME_COUNT, buffed) != nullptr;
    return DispelCleansingWaters(canDispel, true, ToES::DispelTurnOpen(bot, ToES::DispelTurn::CleansingWaters));
}

bool ToESLightningPrisonTrigger::IsActive()
{
    if (!PlayerBotSpec::IsHeal(bot))
        return false;

    Player* stunned = ToES::StunnedMember(bot);
    if (!stunned)
        return false;

    bool const canCleanse =
        ToES::CastableName(botAI, ToES::FRIENDLY_CLEANSE_NAMES, ToES::FRIENDLY_CLEANSE_NAME_COUNT, stunned) != nullptr;
    return canCleanse && DispelLightningPrison(true, true, ToES::SomeoneNeedsHeal(bot)) &&
           ToES::DispelTurnOpen(bot, ToES::DispelTurn::LightningPrison);
}

bool ToESDefiledGroundTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    return ToES::NearestDefiledGround(scene, bot) != nullptr;
}

// --- Tsulong -------------------------------------------------------------------------------------------------------

bool ToESSunbeamEnterTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (ToES::TsulongPhaseOf(scene) != TsulongPhase::Night)
        return false;

    Unit* beam = ToES::NearestSunbeam(scene, bot);
    if (!beam)
        return false;

    bool const holdsAggro = scene.tsulong->GetVictim() == bot;
    bool const inside = InsideBeam(DistanceTo(bot, beam), ToES::BeamScale(beam));
    return EnterSunbeam(true, holdsAggro, inside, ToES::AuraStacks(bot, SPELL_DREAD_SHADOWS),
                        ToES::OthersInBeam(bot, beam));
}

bool ToESSunbeamLeaveTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (ToES::TsulongPhaseOf(scene) != TsulongPhase::Night)
        return false;

    Unit* beam = ToES::NearestSunbeam(scene, bot);
    if (!beam)
        return false;

    bool const holdsAggro = scene.tsulong->GetVictim() == bot;
    bool const inside = InsideBeam(DistanceTo(bot, beam), ToES::BeamScale(beam));
    return LeaveSunbeam(true, holdsAggro, inside, ToES::AuraStacks(bot, SPELL_DREAD_SHADOWS));
}

bool ToESUnstableShaTrigger::IsActive()
{
    if (!ToES::IsDamageDealer(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    Unit* wanted = ToES::WantedUnstableSha(scene);
    Unit* current = AI_VALUE(Unit*, "current target");
    return FocusUnstableSha(true, wanted != nullptr, wanted && wanted == current);
}

bool ToESTerrorKillTrigger::IsActive()
{
    if (!ToES::IsDamageDealer(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    bool const day = ToES::TsulongPhaseOf(scene) == TsulongPhase::Day;
    bool const unstableUp = ToES::WantedUnstableSha(scene) != nullptr;
    Unit* wanted = ToES::WantedTerrorTarget(scene, bot);
    Unit* current = AI_VALUE(Unit*, "current target");
    return FocusTerror(true, day, unstableUp, wanted != nullptr, wanted && wanted == current);
}

bool ToESTerrorTankTrigger::IsActive()
{
    if (!RaidRoles::IsBotMainTank(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    bool const day = ToES::TsulongPhaseOf(scene) == TsulongPhase::Day;
    Unit* terror = ToES::AttackableTerror(scene, bot);
    if (!day || !terror)
        return false;

    bool const onTank = terror->GetVictim() == bot;
    float const spotDistance = Distance(ToES::PointOf(bot), ToES::TerrorSpot(scene));
    return PickUpTerror(true, day, true, onTank) || MoveTerror(true, day, onTank, spotDistance);
}

bool ToESDayStandTrigger::IsActive()
{
    if (!PlayerBotSpec::IsHeal(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    bool const day = ToES::TsulongPhaseOf(scene) == TsulongPhase::Day;
    return day && StandInFront(true, day, Distance(ToES::PointOf(bot), ToES::FrontSpot(scene)));
}

bool ToESDayHealTrigger::IsActive()
{
    if (!PlayerBotSpec::IsHeal(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    bool const day = ToES::TsulongPhaseOf(scene) == TsulongPhase::Day;
    if (!day)
        return false;

    bool const hurt = scene.tsulong->GetHealthPct() < 99.0f;
    if (!HealTsulong(true, day, hurt, ToES::SomeoneCritical(bot)))
        return false;

    return ToES::CastableName(botAI, ToES::DAY_HEAL_NAMES, ToES::DAY_HEAL_NAME_COUNT, scene.tsulong) != nullptr;
}

// --- Lei Shi -------------------------------------------------------------------------------------------------------

bool ToESGetAwayTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!ToES::LeiShiHasAura(scene, SPELL_GET_AWAY))
        return false;

    return AdvanceOnLeiShi(true, PlayerBotSpec::IsMelee(bot), DistanceTo(bot, scene.leiShi));
}

bool ToESHideSpreadTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!ToES::LeiShiHasAura(scene, SPELL_HIDE))
        return false;

    // Only whether the bot is within clue range is used: where she hides is not known from farther away
    bool const seesClues = SeesHideClues(DistanceTo(bot, scene.leiShi));
    float nearest = 1000.0f;
    for (Player* member : ToES::OtherMembers(bot))
        nearest = std::min(nearest, DistanceTo(bot, member));
    return SpreadWhileHidden(true, seesClues, nearest);
}

bool ToESHideAreaTrigger::IsActive()
{
    if (PlayerBotSpec::IsHeal(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    bool const hidden = ToES::LeiShiHasAura(scene, SPELL_HIDE);
    return hidden && AreaAttackHiddenSpot(hidden, SeesHideClues(DistanceTo(bot, scene.leiShi)));
}

bool ToESProtectDpsTrigger::IsActive()
{
    if (!ToES::IsDamageDealer(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    bool const shieldUp = ToES::LeiShiHasAura(scene, SPELL_PROTECT);
    Unit* wanted = ToES::WantedAnimatedProtector(scene, bot);
    Unit* current = AI_VALUE(Unit*, "current target");
    return FocusProtectorOfShield(true, shieldUp, wanted != nullptr, wanted && wanted == current);
}

bool ToESProtectTankTrigger::IsActive()
{
    if (!PlayerBotSpec::IsTank(bot) || PlayerBotSpec::GetGroupTankNum(bot) < 2)
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    bool const shieldUp = ToES::LeiShiHasAura(scene, SPELL_PROTECT);
    if (!shieldUp)
        return false;

    unsigned const number = ProtectNumber(scene.leiShi->GetHealthPct());
    bool const mainTank = PlayerBotSpec::IsMainTank(bot);
    Unit* loose = ToES::ProtectorLoose(scene, bot);
    bool const pickUp = PickUpProtector(TankOnProtectors(mainTank, number), shieldUp, loose != nullptr, false);
    bool const takeBack = TakeLeiShi(TankOnLeiShi(mainTank, number), shieldUp, scene.leiShi->GetVictim() == bot);
    return pickUp || takeBack;
}

// --- Sha of Fear ---------------------------------------------------------------------------------------------------

bool ToESBreathWallTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.sha || !scene.pureLight || !scene.sha->IsInCombat())
        return false;

    bool const behind = BehindWall(ToES::PointOf(bot), ToES::PointOf(scene.pureLight), ToES::PointOf(scene.sha));
    return SeekWall(BreathNear(EnergyPct(scene.sha)), bot->HasAura(SPELL_WALL_OF_LIGHT),
                    bot->HasAura(SPELL_CHAMPION_OF_THE_LIGHT), ToES::ChampionExists(bot), behind);
}

bool ToESLightKeeperTrigger::IsActive()
{
    if (!RaidRoles::IsBotMainTank(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.sha || !scene.pureLight || !scene.sha->IsInCombat())
        return false;

    return HoldTheLight(true, ToES::ChampionExists(bot), DistanceTo(bot, scene.pureLight));
}

bool ToESShrineBowmanTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    Unit* bowman = ToES::AttackableBowman(scene, bot);
    Unit* current = AI_VALUE(Unit*, "current target");
    return KillShrineBowman(PlayerBotSpec::IsHeal(bot), bowman != nullptr, bowman && bowman == current);
}

bool ToESShrineReturnTrigger::IsActive()
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (scene.returnPoints.empty())
        return false;

    bool const bowmanAlive = !scene.bowmen.empty();
    return ReturnFromShrine(bowmanAlive, ToES::UsableReturnPoint(scene, bot) != nullptr);
}

bool ToESThrashTrigger::IsActive()
{
    if (!PlayerBotSpec::IsTank(bot))
        return false;

    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.sha)
        return false;

    return ThrashDefensive(true, scene.sha->HasAura(SPELL_THRASH), scene.sha->GetVictim() == bot);
}
