/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_TOES_POLICY_H
#define AWARE_BOTS_TOES_POLICY_H

#include <cmath>

// Terrace of Endless Spring (map 996), normal 10 and 25 players. The decisions of the strategy in
// src/strategy/raids/ToES live here, with no game types, so tests/test_toes_policy.cpp can run every rule and its
// boundary. The sources of each rule are in docs/raids/terrace-of-endless-spring.md: the facts checked on Wowhead MoP
// Classic and warcraft.wiki.gg on 2026-12-01, the SkyFire boss scripts (src/server/scripts/Pandaria/
// TerraceOfEndlessSpring) and the 5.4.8 Spell.dbc. Heroic-only mechanics are out of scope.
namespace ToESPolicy
{
constexpr unsigned MAP_ID = 996;

// Creatures (terrace_of_endless_spring.h, boss_*.cpp). Regail and Asani are "Ancient" in the script, "Elder" in the
// guides; the entries are the same units.
constexpr unsigned NPC_KAOLAN = 60583;
constexpr unsigned NPC_REGAIL = 60585;
constexpr unsigned NPC_ASANI = 60586;
constexpr unsigned NPC_CORRUPTED_WATERS = 60621;
constexpr unsigned NPC_DEFILED_GROUND = 60906;
constexpr unsigned NPC_TSULONG = 62442;
constexpr unsigned NPC_SUNBEAM = 62849;
// The header's NPC_UNSTABLE_SHA_TARGET (62962) is the dummy that marks where they spawn; the sha itself is 62919
// (creature_template ScriptName npc_unstable_sha, Spell.dbc 122954 Summon Unstable Sha).
constexpr unsigned NPC_UNSTABLE_SHA = 62919;
constexpr unsigned NPC_EMBODIED_TERROR = 62969;
constexpr unsigned NPC_FRIGHT_SPAWN = 62977;
constexpr unsigned NPC_LEI_SHI = 62983;
constexpr unsigned NPC_ANIMATED_PROTECTOR = 62995;
constexpr unsigned NPC_SHA_OF_FEAR = 60999;
constexpr unsigned NPC_PURE_LIGHT = 60788;
constexpr unsigned NPC_YANG_GUOSHI = 61038;
constexpr unsigned NPC_JINLUN_KUN = 61046;
constexpr unsigned NPC_CHENG_KANG = 61042;
constexpr unsigned NPC_RETURN_TO_TERRACE = 65736;

// Spells and auras. The names are the Spell.dbc names of the same ids.
constexpr unsigned SPELL_CLEANSING_WATERS = 117283;   // the heal buff the globe puts on a protector (dispel type magic)
constexpr unsigned SPELL_LIGHTNING_PRISON = 117436;   // the stun Regail's Lightning Prison puts on a member (magic)
constexpr unsigned SPELL_DREAD_SHADOWS = 122768;      // the stacking debuff of Tsulong's night
constexpr unsigned SPELL_SUNBEAM_PROTECTION = 122789; // what a member standing in a Sunbeam carries
constexpr unsigned SPELL_SHA_ACTIVE = 122438;         // on Tsulong while it is night
constexpr unsigned SPELL_GOLD_ACTIVE = 122453;        // on Tsulong while it is day
constexpr unsigned SPELL_GET_AWAY = 123461;           // on Lei Shi during her Get Away! channel
constexpr unsigned SPELL_HIDE = 123244;               // on Lei Shi while she is hidden
constexpr unsigned SPELL_PROTECT = 123250;            // on Lei Shi while the Animated Protectors shield her
constexpr unsigned SPELL_BREATH_OF_FEAR = 119414;
constexpr unsigned SPELL_WALL_OF_LIGHT = 117999;      // what a member behind the wall carries
constexpr unsigned SPELL_CHAMPION_OF_THE_LIGHT = 117866;
constexpr unsigned SPELL_OMINOUS_CACKLE = 129147;     // on a member sent to an outer shrine
constexpr unsigned SPELL_THRASH = 131996;             // on Sha of Fear before the extra attacks

// DBCEnums.h: DIFFICULTY_10MAN_NORMAL is 3 and DIFFICULTY_25MAN_NORMAL is 4. The heroic (5, 6) and the raid finder (7)
// rules differ and are not written here.
constexpr unsigned DIFFICULTY_10MAN_NORMAL_ID = 3;
constexpr unsigned DIFFICULTY_25MAN_NORMAL_ID = 4;

inline bool NormalDifficulty(unsigned difficultyId)
{
    return difficultyId == DIFFICULTY_10MAN_NORMAL_ID || difficultyId == DIFFICULTY_25MAN_NORMAL_ID;
}

struct Point
{
    float x;
    float y;
};

inline float Distance(Point const& a, Point const& b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

// The point `distance` yards from `origin` along `orientation` (radians, the game's convention)
inline Point PointAlong(Point const& origin, float orientation, float distance)
{
    return {origin.x + std::cos(orientation) * distance, origin.y + std::sin(orientation) * distance};
}

// Where a rule names the target of the damage dealers, the stock "assist the tank" choice must not take the bot off it:
// the tank's target is whatever it holds, not what the encounter wants killed first.
inline bool HoldFocus(bool damageDealer, bool focusTargetExists)
{
    return damageDealer && focusTargetExists;
}

// --- Protectors of the Endless -------------------------------------------------------------------------------------

// Spell.dbc: Defiled Ground's area aura (118091, radius index 100) reaches 4.5 yards from the ground's centre.
constexpr float DEFILED_GROUND_RADIUS = 4.5f;
// A step of margin so a member does not stop on the edge of the circle.
constexpr float DEFILED_GROUND_MARGIN = 1.5f;
// Purified (117235, radius index 18 in Spell.dbc) reaches 15 yards from the Corrupted Waters that died. The guides say
// 20; the bots keep to the smaller figure so both hold.
constexpr float WATERS_PURIFIED_RADIUS = 15.0f;
constexpr float WATERS_STAND_LIMIT = WATERS_PURIFIED_RADIUS - 1.0f;
constexpr float WATERS_STAND_TARGET = 10.0f;
// A protector below this health percent has its death at hand; the death of one heals the others in full.
constexpr float PROTECTOR_LOW_PCT = 20.0f;
// An area spell that lands on a protector also reaches the ones standing this close to it (a common spell radius).
constexpr float AREA_SPELL_REACH = 10.0f;
// A second dispel inside this window would find the buff already gone: one global cooldown.
constexpr unsigned DISPEL_TURN_MS = 1500;

// The kill order of the guides: Protector Kaolan, Elder Regail, Elder Asani. Returns the entry of the first one alive.
inline unsigned NextProtector(bool kaolanAlive, bool regailAlive, bool asaniAlive)
{
    if (kaolanAlive)
        return NPC_KAOLAN;
    if (regailAlive)
        return NPC_REGAIL;
    return asaniAlive ? NPC_ASANI : 0;
}

// A damage dealer works on the protector of the kill order unless Corrupted Waters stands, which dies first, and
// unless it is on that protector already.
inline bool FocusProtector(bool damageDealer, unsigned wantedEntry, unsigned currentEntry, bool watersAlive)
{
    return damageDealer && wantedEntry != 0 && wantedEntry != currentEntry && !watersAlive;
}

inline bool FocusCorruptedWaters(bool damageDealer, bool watersAttackable, bool alreadyTarget)
{
    return damageDealer && watersAttackable && !alreadyTarget;
}

// Damage dealers stand within reach of the Purified aura while the waters live, so the death of the waters buffs them.
inline bool StandByWaters(bool damageDealer, bool watersAlive, float distance)
{
    return damageDealer && watersAlive && distance > WATERS_STAND_LIMIT;
}

// Asani's Cleansing Waters heals a protector until it is dispelled: the first bot of a turn that can remove a magic
// buff from an enemy does it, the rest wait one global cooldown.
inline bool DispelCleansingWaters(bool canDispelEnemyBuff, bool protectorBuffed, bool turnReady)
{
    return canDispelEnemyBuff && protectorBuffed && turnReady;
}

inline bool DispelTurnReady(unsigned long long nowMs, unsigned long long lastMs)
{
    return lastMs == 0 || nowMs - lastMs >= DISPEL_TURN_MS;
}

// Lightning Prison is a magic stun on two or three members. Its dispel waits behind every heal: a healer dispels only
// while nobody needs one, and the stock party dispel does the same (BlockPrisonDispel).
inline bool DispelLightningPrison(bool healer, bool memberStunned, bool someoneNeedsHeal)
{
    return healer && memberStunned && !someoneNeedsHeal;
}

inline bool BlockPrisonDispel(bool dispelOnStunnedMember, bool someoneNeedsHeal)
{
    return dispelOnStunnedMember && someoneNeedsHeal;
}

// Defiled Ground stays on the floor: a member inside, or a step from the edge, walks out.
inline bool LeaveDefiledGround(float distanceToGround)
{
    return distanceToGround < DEFILED_GROUND_RADIUS + DEFILED_GROUND_MARGIN;
}

// With one protector near death an area spell that reaches two protectors wastes its damage on the other one, which
// the first one's death heals in full.
inline bool BlockProtectorAoe(bool areaSpell, bool someProtectorLow, unsigned protectorsInReach)
{
    return areaSpell && someProtectorLow && protectorsInReach >= 2;
}

// --- Tsulong -------------------------------------------------------------------------------------------------------

enum class TsulongPhase
{
    Unknown,
    Night,
    Day
};

inline TsulongPhase PhaseOf(bool hasNightAura, bool hasDayAura)
{
    if (hasDayAura)
        return TsulongPhase::Day;
    return hasNightAura ? TsulongPhase::Night : TsulongPhase::Unknown;
}

// "High" for the guides: sixteen seconds of exposure at one stack every two seconds (Spell.dbc: 122767 ticks every
// 2 s).
constexpr unsigned DREAD_STACKS_ENTER = 8;
// The beam shrinks with every member that steps in, so only three share it at a time.
constexpr unsigned BEAM_OTHERS_INSIDE_MAX = 2;
// The script (boss_tsulong.cpp, spell_sunbeam) takes the beam's size as the distance at which a player is inside.
inline bool InsideBeam(float distanceToBeam, float beamScale)
{
    return distanceToBeam <= beamScale;
}

// The tank that holds Tsulong stays; the other members, the tank without aggro included, step in when their stacks are
// high and the beam has room.
inline bool EnterSunbeam(bool night, bool holdsAggro, bool inside, unsigned stacks, unsigned othersInside)
{
    return night && !holdsAggro && !inside && stacks >= DREAD_STACKS_ENTER && othersInside <= BEAM_OTHERS_INSIDE_MAX;
}

// Standing in the beam clears the stacks and keeps a place; with none left the member steps out to make room.
inline bool LeaveSunbeam(bool night, bool holdsAggro, bool inside, unsigned stacks)
{
    return night && !holdsAggro && inside && stacks == 0;
}

constexpr float BEAM_LEAVE_MARGIN = 1.5f;

// A Sunbeam member walks to the middle third of the beam, well inside the edge.
inline float BeamStandDistance(float beamScale)
{
    return beamScale / 3.0f;
}

// Unstable Sha reach Tsulong and hurt him by day: they die before anything else.
inline bool FocusUnstableSha(bool damageDealer, bool unstableAttackable, bool alreadyTarget)
{
    return damageDealer && unstableAttackable && !alreadyTarget;
}

// Embodied Terror and the Fright Spawns of its death only get damage while no Unstable Sha is up.
inline bool FocusTerror(bool damageDealer, bool day, bool unstableUp, bool terrorOrFrightAttackable, bool alreadyTarget)
{
    return damageDealer && day && !unstableUp && terrorOrFrightAttackable && !alreadyTarget;
}

constexpr float TERROR_DISTANCE = 20.0f;
constexpr float TERROR_SPOT_TOLERANCE = 4.0f;

// The tank that picks the Embodied Terror up walks it about twenty yards in front of Tsulong.
inline bool MoveTerror(bool designatedTank, bool day, bool terrorOnTank, float distanceToSpot)
{
    return designatedTank && day && terrorOnTank && distanceToSpot > TERROR_SPOT_TOLERANCE;
}

inline bool PickUpTerror(bool designatedTank, bool day, bool terrorAttackable, bool terrorOnTank)
{
    return designatedTank && day && terrorAttackable && !terrorOnTank;
}

constexpr float HEALER_FRONT_DISTANCE = 16.0f;
constexpr float HEALER_FRONT_TOLERANCE = 8.0f;

// Sun Breath goes out in front of Tsulong (the script faces it along Tsulong's orientation); healers stand there.
inline bool StandInFront(bool healer, bool day, float distanceToSpot)
{
    return healer && day && distanceToSpot > HEALER_FRONT_TOLERANCE;
}

// By day the healers heal Tsulong; a member at critical health comes first.
inline bool HealTsulong(bool healer, bool day, bool tsulongHurt, bool someoneCritical)
{
    return healer && day && tsulongHurt && !someoneCritical;
}

// Damage on Tsulong by day ends the fight in his defeat: no harmful action aims at him then.
inline bool BlockDayHarm(bool targetIsDayTsulong, bool harmful)
{
    return targetIsDayTsulong && harmful;
}

// --- Lei Shi -------------------------------------------------------------------------------------------------------

constexpr float GET_AWAY_MELEE_STAND = 5.0f;
constexpr float GET_AWAY_RANGED_STAND = 20.0f;

// During Get Away! the raid walks towards her and keeps damaging her: 4 percent of her health ends the channel.
inline bool AdvanceOnLeiShi(bool getAwayActive, bool melee, float distance)
{
    return getAwayActive && distance > (melee ? GET_AWAY_MELEE_STAND : GET_AWAY_RANGED_STAND);
}

// About ten yards from the spot where she hid a member sees the clues; the others cannot tell where she is.
constexpr float HIDE_CLUE_RANGE = 10.0f;
constexpr float HIDE_SPREAD_DISTANCE = 8.0f;

inline bool SeesHideClues(float distanceToHiddenSpot)
{
    return distanceToHiddenSpot <= HIDE_CLUE_RANGE;
}

// While she hides, members out of clue range keep apart (her Spray goes at random members).
inline bool SpreadWhileHidden(bool hidden, bool seesClues, float distanceToNearestMember)
{
    return hidden && !seesClues && distanceToNearestMember < HIDE_SPREAD_DISTANCE;
}

inline bool AreaAttackHiddenSpot(bool hidden, bool seesClues)
{
    return hidden && seesClues;
}

// She cannot be targeted while hidden, but area damage still reaches her: only an area attack from a member that sees
// the clues may aim at her.
inline bool BlockHiddenHarm(bool targetIsHiddenLeiShi, bool harmful, bool areaAttack, bool seesClues)
{
    return targetIsHiddenLeiShi && harmful && !(areaAttack && seesClues);
}

// Lei Shi shields herself at 80, 60, 40 and 20 percent. The number of the shield that is up follows from her health:
// she sits between its threshold and the next. Zero while she is above the first threshold.
inline unsigned ProtectNumber(float leiShiHealthPct)
{
    unsigned number = 0;
    for (float threshold : {80.0f, 60.0f, 40.0f, 20.0f})
        if (leiShiHealthPct <= threshold)
            ++number;
    return number;
}

// The two tanks swap at each shield: the second tank picks the protectors up at the first and third, the main tank at
// the second and fourth, and the other one holds Lei Shi.
inline bool TankOnProtectors(bool mainTank, unsigned protectNumber)
{
    if (protectNumber == 0)
        return false;
    bool const oddShield = (protectNumber % 2) == 1;
    return oddShield ? !mainTank : mainTank;
}

inline bool TankOnLeiShi(bool mainTank, unsigned protectNumber)
{
    if (protectNumber == 0)
        return false;
    return !TankOnProtectors(mainTank, protectNumber);
}

// The shield ends when one active Animated Protector dies: the damage dealers pick the weakest.
inline bool FocusProtectorOfShield(bool damageDealer, bool shieldUp, bool protectorAttackable, bool alreadyTarget)
{
    return damageDealer && shieldUp && protectorAttackable && !alreadyTarget;
}

inline bool PickUpProtector(bool tankOnProtectors, bool shieldUp, bool protectorAttackable, bool protectorOnTank)
{
    return tankOnProtectors && shieldUp && protectorAttackable && !protectorOnTank;
}

inline bool TakeLeiShi(bool tankOnLeiShi, bool shieldUp, bool leiShiOnTank)
{
    return tankOnLeiShi && shieldUp && !leiShiOnTank;
}

// --- Sha of Fear ---------------------------------------------------------------------------------------------------

// The script (boss_sha_of_fear.cpp, npc_pure_light_terrace) protects the members in a 60 degree arc behind the Pure
// Light: half the arc each side of the line from the boss through the light.
constexpr float WALL_COS_HALF_ARC = 0.8660254f;  // cos(30 degrees)
constexpr float WALL_SPOT_DISTANCE = 8.0f;
constexpr float WALL_SPOT_MARGIN = 2.0f;

// True when the point lies behind the light as seen from the boss, inside the arc
inline bool BehindWall(Point const& point, Point const& light, Point const& boss)
{
    float const lineX = light.x - boss.x;
    float const lineY = light.y - boss.y;
    float const lineLength = std::sqrt(lineX * lineX + lineY * lineY);
    float const offsetX = point.x - light.x;
    float const offsetY = point.y - light.y;
    float const offsetLength = std::sqrt(offsetX * offsetX + offsetY * offsetY);
    if (lineLength < 0.01f || offsetLength < 0.01f)
        return false;

    float const along = (offsetX * lineX + offsetY * lineY) / lineLength;
    return along > 0.0f && along / offsetLength >= WALL_COS_HALF_ARC;
}

inline Point WallSpot(Point const& light, Point const& boss)
{
    float const lineX = light.x - boss.x;
    float const lineY = light.y - boss.y;
    float const lineLength = std::sqrt(lineX * lineX + lineY * lineY);
    if (lineLength < 0.01f)
        return light;

    return {light.x + lineX / lineLength * WALL_SPOT_DISTANCE, light.y + lineY / lineLength * WALL_SPOT_DISTANCE};
}

// Breath of Fear is an instant cast (Spell.dbc: no cast time, 1.5 s of damage) that comes when the boss's energy bar is
// full (EVENT_CHECK_ENERGY in the script), so there is no cast bar to read. A member watches the bar, as a player does
// on the encounter frame, and takes its place behind the wall when the bar nears its end.
constexpr float BREATH_ENERGY_CUE_PCT = 85.0f;

inline bool BreathNear(float energyPct)
{
    return energyPct >= BREATH_ENERGY_CUE_PCT;
}

// Around the breath a member without the wall's protection steps behind the wall; with no Champion at the light there
// is no wall to stand behind.
inline bool SeekWall(bool breathNear, bool hasWallAura, bool isChampion, bool wallStands, bool alreadyBehind)
{
    return breathNear && wallStands && !hasWallAura && !isChampion && !alreadyBehind;
}

// The script makes the Champion of the Light the member within three yards of the light (spell_champion_of_light),
// and the boss attacks the Champion. One tank stands there so the wall exists.
constexpr float LIGHT_KEEPER_RADIUS = 2.0f;

inline bool HoldTheLight(bool lightKeeper, bool championExists, float distanceToLight)
{
    return lightKeeper && !championExists && distanceToLight > LIGHT_KEEPER_RADIUS;
}

// Ominous Cackle sends members to an outer shrine, where the ones that do not heal kill the crossbowman; the shrine
// lets them back after. The crossbowmen stand at the shrines only, so one in sight means the member is at a shrine.
inline bool KillShrineBowman(bool healer, bool bowmanAttackable, bool alreadyTarget)
{
    return !healer && bowmanAttackable && !alreadyTarget;
}

// How far from the return point a member still sees it glow and walks to it
constexpr float SHRINE_RETURN_REACH = 45.0f;

inline bool ReturnFromShrine(bool bowmanAlive, bool returnPointUsable)
{
    return !bowmanAlive && returnPointUsable;
}

// Thrash makes the boss's next melee hits come in extra attacks: the tank it hits takes a defensive.
inline bool ThrashDefensive(bool tank, bool bossHasThrash, bool bossTargetsTank)
{
    return tank && bossHasThrash && bossTargetsTank;
}
}  // namespace ToESPolicy

#endif
