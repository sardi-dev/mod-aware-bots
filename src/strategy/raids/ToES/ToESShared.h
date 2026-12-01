/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef PLAYERBOTS_TOESSHARED_H
#define PLAYERBOTS_TOESSHARED_H

#include <vector>

#include "Common.h"
#include "ToESPolicy.h"

class Action;
class Player;
class PlayerbotAI;
class Unit;

// Terrace of Endless Spring, normal 10 and 25 players. The units and auras the triggers, actions and multipliers read,
// found the way a player finds them: by looking at what stands near. Names and ids are in ToESPolicy.h; the sources of
// every rule are in docs/raids/terrace-of-endless-spring.md. Kept in a namespace because the raid headers share one
// translation unit (RaidContexts.cpp) and name the same creatures.
namespace ToES
{
// What a bot sees of the fight from one pass over the creatures near it. Lists hold only living creatures.
struct Scene
{
    Player* bot = nullptr;

    Unit* kaolan = nullptr;
    Unit* regail = nullptr;
    Unit* asani = nullptr;
    Unit* corruptedWaters = nullptr;
    std::vector<Unit*> defiledGrounds;

    Unit* tsulong = nullptr;
    std::vector<Unit*> sunbeams;
    std::vector<Unit*> unstableSha;
    std::vector<Unit*> terrors;
    std::vector<Unit*> frightSpawns;

    Unit* leiShi = nullptr;
    std::vector<Unit*> animatedProtectors;

    Unit* sha = nullptr;
    Unit* pureLight = nullptr;
    std::vector<Unit*> bowmen;
    std::vector<Unit*> returnPoints;

    // A protector in combat: the fight is on, not only in sight. Out of combat the protectors are not to be pulled by
    // a bot that sees them.
    bool ProtectorsEngaged() const
    {
        for (Unit const* protector : {kaolan, regail, asani})
            if (protector && protector->IsInCombat())
                return true;
        return false;
    }
};

// One pass per bot and millisecond: the triggers of a bot run together in one engine tick and would each repeat it.
// The reference stays valid until the next Scan call for another bot on the same thread.
Scene const& Scan(PlayerbotAI* botAI);

// Alive, hostile to the bot and not flagged untouchable
bool Attackable(Player* bot, Unit* unit);

// A role the encounter cares about: a damage dealer is neither tank nor healer
bool IsDamageDealer(Player* bot);

// The stacks of an aura of the unit, zero without it
uint32 AuraStacks(Unit* unit, uint32 spellId);

// A group member below the low or the critical health of the configuration, the bot itself included
bool SomeoneNeedsHeal(Player* bot);
bool SomeoneCritical(Player* bot);

// Living group members on the bot's map other than the bot
std::vector<Player*> OtherMembers(Player* bot);

// Where the bot stands, as a policy point
ToESPolicy::Point PointOf(Unit const* unit);

// A tank's taunt by class; false when the class has none or the cast did not start
bool Taunt(PlayerbotAI* botAI, Unit* target);

// The area spell names a bot may use against a spot (the Hide phase), by name so every class that has one finds it
extern char const* const AREA_SPELL_NAMES[];
extern uint32 const AREA_SPELL_NAME_COUNT;

// The offensive magic dispels by name (a spell that removes a buff from an enemy)
extern char const* const ENEMY_DISPEL_NAMES[];
extern uint32 const ENEMY_DISPEL_NAME_COUNT;

// The magic cleanses of the healing specialisations (Purify, Cleanse, Purify Spirit, Nature's Cure, Detox)
extern char const* const FRIENDLY_CLEANSE_NAMES[];
extern uint32 const FRIENDLY_CLEANSE_NAME_COUNT;

// The quick direct heals a healer casts on Tsulong, cheapest and fastest first: the script lets one heal restore at
// most five percent of his health
extern char const* const DAY_HEAL_NAMES[];
extern uint32 const DAY_HEAL_NAME_COUNT;

// Tank defensives against Sha of Fear's extra attacks, by name
extern char const* const THRASH_DEFENSIVE_NAMES[];
extern uint32 const THRASH_DEFENSIVE_NAME_COUNT;

// The first spell of the list the bot can cast on the target now, or null
char const* CastableName(PlayerbotAI* botAI, char const* const* names, uint32 count, Unit* target);

// The two dispels of the encounter each have one turn clock per instance, so the bots that can do them do not all cast
// at the same moment: Open asks, Claim takes the turn once the cast starts.
enum class DispelTurn
{
    CleansingWaters,
    LightningPrison
};
bool DispelTurnOpen(Player* bot, DispelTurn turn);
bool ClaimDispelTurn(Player* bot, DispelTurn turn);

// The Sunbeam's radius: the script takes the creature's scale as the distance at which a member stands inside
float BeamScale(Unit* sunbeam);

// How many group members other than the bot stand inside the beam
uint32 OthersInBeam(Player* bot, Unit* sunbeam);

// What an action does to its target, read from the spell of a cast action: an attack or a harmful spell is harmful, a
// spell that hits an area (or a stock area-attack action) is an area attack. Heals, cleanses, buffs and interrupts are
// neither.
struct ActionKind
{
    bool harmful = false;
    bool area = false;
};
ActionKind KindOf(PlayerbotAI* botAI, Action* action);

// The choices the rules make, shared by the trigger that notices a duty and the action that does it, so the two never
// disagree. Each returns null when the bot has no such choice to make.

// Protectors of the Endless
Unit* WantedProtector(Scene const& scene);                       // the first alive in the kill order
Unit* WantedCorruptedWaters(Scene const& scene);                 // the globe, while it lives
Unit* BuffedProtector(Scene const& scene);                       // a protector carrying Cleansing Waters
Player* StunnedMember(Player* bot);                              // the nearest member held by Lightning Prison
Unit* NearestDefiledGround(Scene const& scene, Player* bot);     // the ground the bot stands too close to, if any

// Tsulong
ToESPolicy::TsulongPhase TsulongPhaseOf(Scene const& scene);
Unit* NearestSunbeam(Scene const& scene, Player* bot);
Unit* WantedUnstableSha(Scene const& scene);                     // the one closest to Tsulong
Unit* WantedTerrorTarget(Scene const& scene, Player* bot);       // Fright Spawns first, then the Embodied Terror
Unit* AttackableTerror(Scene const& scene, Player* bot);
ToESPolicy::Point TerrorSpot(Scene const& scene);                // twenty yards in front of Tsulong
ToESPolicy::Point FrontSpot(Scene const& scene);                 // where the healers stand

// Lei Shi
bool LeiShiHasAura(Scene const& scene, uint32 spellId);
Unit* WantedAnimatedProtector(Scene const& scene, Player* bot);  // the weakest active one
Unit* ProtectorLoose(Scene const& scene, Player* bot);           // an active one that is not on the bot

// True when a rule names a target for the bot as a damage dealer right now: the protectors or the Corrupted Waters, an
// Unstable Sha, a Fright Spawn or the Embodied Terror, an active Animated Protector, a shrine's crossbowman
bool HasFocusTarget(Scene const& scene, Player* bot);

// Sha of Fear
bool ChampionExists(Player* bot);
Unit* AttackableBowman(Scene const& scene, Player* bot);
Unit* UsableReturnPoint(Scene const& scene, Player* bot);
}  // namespace ToES

#endif
