/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "CcDutyTargetValue.h"

#include "AttackersValue.h"
#include "Creature.h"
#include "CrowdControlMarkPolicy.h"
#include "PatrolPullHold.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Map.h"
#include "Log.h"
#include "CrowdControlDutyPolicy.h"
#include "DpsRotationMath.h"
#include "Group.h"
#include "Playerbots.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotSpec.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

#include <algorithm>

namespace
{
using CrowdControlDutyPolicy::Spell;

// BT-165: the owner's control spells, one row per spell (owner decisions 2026-11-12).
struct ControlSpell
{
    uint8 playerClass;
    Spell policy;
    uint32 spellId;
    char const* name;
};

constexpr uint32 SpellPolymorph = 118;
constexpr uint32 SpellHex = 51514;
constexpr uint32 SpellRepentance = 20066;
constexpr uint32 SpellHibernate = 2637;
constexpr uint32 SpellCyclone = 33786;
constexpr uint32 SpellFreezingTrap = 1499;
constexpr uint32 SpellSap = 6770;
constexpr uint32 SpellShackleUndead = 9484;
constexpr uint32 SpellTrapLauncher = 77769;

ControlSpell const ControlSpells[] = {
    {CLASS_MAGE, Spell::Polymorph, SpellPolymorph, "polymorph"},
    {CLASS_SHAMAN, Spell::Hex, SpellHex, "hex"},
    {CLASS_PALADIN, Spell::Repentance, SpellRepentance, "repentance"},
    {CLASS_DRUID, Spell::Hibernate, SpellHibernate, "hibernate"},
    {CLASS_DRUID, Spell::Cyclone, SpellCyclone, "cyclone"},
    {CLASS_HUNTER, Spell::FreezingTrap, SpellFreezingTrap, "freezing trap"},
    {CLASS_ROGUE, Spell::Sap, SpellSap, "sap"},
    {CLASS_PRIEST, Spell::ShackleUndead, SpellShackleUndead, "shackle undead"},
};

// Scan order of the marks: the first mark this bot controls is its duty target.
unsigned const ControlIcons[] = {CrowdControlDutyPolicy::MoonIcon, CrowdControlDutyPolicy::SquareIcon,
                                 CrowdControlDutyPolicy::TriangleIcon};

constexpr uint32 CcDutyRefreshMs = 250;

// Yards inside the spell's maximum range where the controller stops walking, and the slack that keeps a bot standing
// at the stop point from walking again on the next decision.
constexpr float ApproachMarginYards = 5.0f;
constexpr float RangeSlackYards = 2.0f;

constexpr uint32 TypeMask(uint32 creatureType) { return 1u << (creatureType - 1); }
constexpr uint32 BeastOrDragonkinMask = TypeMask(CREATURE_TYPE_BEAST) | TypeMask(CREATURE_TYPE_DRAGONKIN);
constexpr uint32 UndeadMask = TypeMask(CREATURE_TYPE_UNDEAD);

bool IsControlIcon(unsigned icon)
{
    for (unsigned const controlIcon : ControlIcons)
        if (controlIcon == icon)
            return true;
    return false;
}

bool TypeFits(ControlSpell const& spell, Unit* target)
{
    Creature* creature = target->ToCreature();
    if (!creature || creature->isWorldBoss() || creature->IsDungeonBoss())
        return false;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spell.spellId);
    if (!info || !info->CheckTargetCreatureType(target))
        return false;

    uint32 const mask = target->GetCreatureTypeMask();
    switch (spell.policy)
    {
        case Spell::Hibernate: return (mask & BeastOrDragonkinMask) != 0;
        case Spell::Cyclone: return (mask & BeastOrDragonkinMask) == 0;
        case Spell::ShackleUndead: return (mask & UndeadMask) != 0;
        case Spell::Sap: return !target->IsInCombat(); // Owner: Sap only on a non-combat target.
        default: return true;
    }
}

bool CanControl(Player* member, unsigned icon, Unit* mark)
{
    for (ControlSpell const& spell : ControlSpells)
        if (spell.playerClass == member->getClass() && CrowdControlDutyPolicy::MatchesMark(icon, spell.policy) &&
            member->HasSpell(spell.spellId) && TypeFits(spell, mark))
            return true;
    return false;
}

// The control spell this bot would cast on `target`: its class, a spell it knows, a type that fits.
ControlSpell const* OwnSpell(Player* bot, Unit* target)
{
    for (ControlSpell const& spell : ControlSpells)
        if (spell.playerClass == bot->getClass() && bot->HasSpell(spell.spellId) && TypeFits(spell, target))
            return &spell;
    return nullptr;
}

float MaxRangeOf(ControlSpell const& spell, Player* bot)
{
    // BT-796: the trap itself has range 0 (it lies at the hunter's feet); the Trap Launcher throws it 40 yd.
    if (spell.policy == Spell::FreezingTrap)
        return DpsRotationMath::Hunter::FreezingTrapReach(bot->HasSpell(SpellTrapLauncher), bot->getLevel());
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spell.spellId);
    return info ? info->GetMaxRange(false, bot) : 0.0f;
}

// The guid of the one bot that controls `icon`, or 0 when no group bot can.
uint64 ControllerGuid(Group* group, unsigned icon, Unit* mark)
{
    CrowdControlDutyPolicy::Selection selection;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->FindMap() != mark->FindMap())
            continue;

        // A bot without the cc strategy would never act on the mark, so it must not own it.
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        bool const eligible =
            memberAI && memberAI->HasStrategy("cc", BOT_STATE_COMBAT) && CanControl(member, icon, mark);
        selection.Add({member->GetGUID(), eligible, PlayerBotSpec::IsTank(member), PlayerBotSpec::IsHeal(member)});
    }
    return selection.Guid();
}

// BT-796: the controller of a trap mark throws it with the Trap Launcher, so the trap lands on the mob and shows on it.
bool ControllerLaunches(Group* group, unsigned icon, Unit* mark)
{
    uint64 const guid = ControllerGuid(group, icon, mark);
    for (GroupReference* ref = group->GetFirstMember(); guid && ref; ref = ref->next())
        if (Player* member = ref->GetSource())
            if (member->GetGUID() == guid)
                return member->HasSpell(SpellTrapLauncher) && member->getLevel() >= DpsRotationMath::Hunter::TRAP_LAUNCHER_LEVEL;
    return false;
}

uint64 CachedControllerGuid(std::vector<Player*> const& members, unsigned icon, Unit* mark)
{
    CrowdControlDutyPolicy::Selection selection;
    for (Player* member : members)
    {
        if (!member || !member->IsAlive() || member->FindMap() != mark->FindMap())
            continue;
        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        bool const eligible = memberAI && memberAI->HasStrategy("cc", BOT_STATE_COMBAT) && CanControl(member, icon, mark);
        selection.Add({member->GetGUID(), eligible, PlayerBotSpec::IsTank(member), PlayerBotSpec::IsHeal(member)});
    }
    return selection.Guid();
}

// BT-165: the tank holds the mob, or a human is already hitting it: leave it alone.
bool IsMarkSafe(Group* group, Unit* mark)
{
    bool tankTarget = false;
    bool humanAttacking = false;
    uint64 const markGuid = mark->GetGUID();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->FindMap() != mark->FindMap())
            continue;

        bool const targetsMark = member->GetTarget() == markGuid ||
                                 (member->GetVictim() && member->GetVictim()->GetGUID() == markGuid);
        if (PlayerBotSpec::IsTank(member))
            tankTarget = tankTarget || targetsMark;
        else if (!GET_PLAYERBOT_AI(member))
            humanAttacking = humanAttacking || (member->GetVictim() && member->GetVictim()->GetGUID() == markGuid);
    }
    return CrowdControlDutyPolicy::SafeTarget(mark->IsAlive(), tankTarget, humanAttacking);
}

uint64 DutyGuid(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    for (unsigned const icon : ControlIcons)
    {
        Unit* mark = CcDuty::MarkedUnit(botAI, group, icon);
        if (mark && IsMarkSafe(group, mark) && ControllerGuid(group, icon, mark) == bot->GetGUID())
            return mark->GetGUID();
    }
    return 0;
}
}  // namespace

namespace CcDuty
{
namespace
{
CrowdControlMarkPolicy::Type MarkType(Unit* unit)
{
    using CrowdControlMarkPolicy::Type;
    switch (unit->GetCreatureType())
    {
        case CREATURE_TYPE_BEAST: return Type::Beast;
        case CREATURE_TYPE_DRAGONKIN: return Type::Dragonkin;
        case CREATURE_TYPE_DEMON: return Type::Demon;
        case CREATURE_TYPE_GIANT: return Type::Giant;
        case CREATURE_TYPE_HUMANOID: return Type::Humanoid;
        case CREATURE_TYPE_UNDEAD: return Type::Undead;
        default: return Type::Other;
    }
}

bool IsCaster(Creature* creature)
{
    CreatureTemplate const* tmpl = creature ? creature->GetCreatureTemplate() : nullptr;
    return tmpl && (tmpl->unit_class == CLASS_MAGE || tmpl->unit_class == CLASS_PALADIN);
}

bool AlreadyMarked(Group* group, uint64 guid)
{
    for (unsigned icon = 0; icon < TARGETICONCOUNT; ++icon)
        if (group->GetTargetIcon(icon) == guid)
            return true;
    return false;
}
}

// True when the fight has no uncontrolled attacker left for RELEASE_SECONDS and the skull is down: the marks on the
// controlled mobs then go, so the group kills them.
static bool ReleaseNow(PlayerbotAI* ai, CrowdControlMarkPolicy::State& state, bool fighting, Unit* skull)
{
    Group* group = ai->GetBot()->GetGroup();
    unsigned uncontrolled = 0;
    unsigned alive = 0;
    for (unsigned i = 0; i < state.count; ++i)
        if (Unit* mob = ai->GetUnit(state.mobs[i]))
            if (mob->IsAlive())
                ++alive;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive())
            continue;
        for (Unit* attacker : member->getAttackers())
        {
            if (!attacker || !attacker->IsAlive() || !member->IsHostileTo(attacker))
                continue;
            bool own = false;
            for (unsigned i = 0; i < state.count; ++i)
                own = own || state.mobs[i] == attacker->GetGUID();
            if (!own)
                ++uncontrolled;
        }
    }
    long const now = long(time(nullptr));
    if (!fighting || uncontrolled)
        state.clearSince = 0;
    else if (!state.clearSince)
        state.clearSince = now;
    return CrowdControlMarkPolicy::ReleaseDue(state.combat, !skull || !skull->IsAlive(), uncontrolled, alive,
                                              state.clearSince, now);
}

void WatchDuty(PlayerbotAI* ai)
{
    Player* bot = ai->GetBot();
    Group* group = bot->GetGroup();
    // Dungeons only: open-world groups keep stale icons for hours (review before build 74)
    if (!group || group->isRaidGroup() || !bot->IsAlive() || !bot->GetMap()->IsDungeon())
        return;
    unsigned marked = 0;
    for (unsigned const icon : ControlIcons)
        if (group->GetTargetIcon(icon))
            ++marked;
    if (!marked)
        return;
    uint32 const now = getMSTime();
    auto& state = ai->ccMarkState;
    if (state.watchedAtMs && now - state.watchedAtMs < DutyDiagMs)
        return;
    state.watchedAtMs = now ? now : 1;

    // The same walk as the duty target, one line per mark with the first condition that fails.
    std::string verdict;
    for (unsigned const icon : ControlIcons)
    {
        if (!group->GetTargetIcon(icon))
            continue;
        char const* name = icon == CrowdControlDutyPolicy::TriangleIcon ? "triangle" :
                           icon == CrowdControlDutyPolicy::MoonIcon ? "moon" : "square";
        Unit* mark = ai->GetUnit(group->GetTargetIcon(icon));
        char const* why = "mine";
        if (!mark || !mark->IsAlive())
            why = "mark not found or dead";
        else if (!AttackersValue::IsPossibleTarget(mark, bot))
            why = "mark not a possible target";
        else if (!IsMarkSafe(group, mark))
            why = "mark not safe (the tank or a player holds it)";
        else
        {
            uint64 const controller = ControllerGuid(group, icon, mark);
            if (!controller)
                why = "no group bot can control it";
            else if (controller != bot->GetGUID())
                why = "another bot controls it";
        }
        verdict += std::string(verdict.empty() ? "" : "; ") + name + "=" + why;
    }
    char flags[64];
    snprintf(flags, sizeof(flags), "cc combat=%d nc=%d state=%u active=%d",
             ai->HasStrategy("cc", BOT_STATE_COMBAT) ? 1 : 0, ai->HasStrategy("cc", BOT_STATE_NON_COMBAT) ? 1 : 0,
             unsigned(ai->GetState()), ai->AllowActivity() ? 1 : 0);
    // A stale icon left after a pull would repeat the same line every 3 s; only a change is news.
    std::size_t const line = std::hash<std::string>()(verdict + flags);
    if (line == state.watchedLine)
        return;
    state.watchedLine = line;
    SF_LOG_INFO("playerbots", "[CC] %s watch %s | %s", bot->GetName().c_str(), verdict.c_str(), flags);
}

void UpdateMarks(PlayerbotAI* ai)
{
    WatchDuty(ai);
    auto& state = ai->ccMarkState;
    if (!state.skull)
        return;
    Player* tank = ai->GetBot();
    Group* group = tank->GetGroup();
    if (!group || group->GetGUID() != state.group)
    {
        state = CrowdControlMarkPolicy::State();
        return;
    }
    bool fighting = tank->IsInCombat();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (Player* member = ref->GetSource())
            fighting = fighting || (member->IsAlive() && member->IsInCombat());
    if (fighting)
        state.combat = true;
    Unit* skull = ai->GetUnit(state.skull);
    bool const finished = (state.combat && !fighting) || !tank->IsAlive() ||
                          (!state.combat && (group->GetTargetIcon(7) != state.skull || !skull || !skull->IsAlive()));
    bool const release = !finished && state.combat && ReleaseNow(ai, state, fighting, skull);
    for (unsigned i = 0; i < state.count; ++i)
    {
        Unit* mob = ai->GetUnit(state.mobs[i]);
        // A mark nobody can keep up is no use: with its controller dead, or a Sap that cannot be cast in combat, the mob
        // would stay marked and nobody would hit it (the tank and the damage dealers skip the moon for good).
        bool const orphaned = state.combat && mob && mob->IsAlive() &&
                              ControllerGuid(group, state.icons[i], mob) == 0;
        if (state.mobs[i] && (finished || release || orphaned || !mob || !mob->IsAlive()))
        {
            if (group->GetTargetIcon(state.icons[i]) == state.mobs[i])
                group->SetTargetIcon(state.icons[i], tank->GetGUID(), ObjectGuid(uint64(0)), 0);
            if (mob && mob->IsAlive() && (release || orphaned))
                SF_LOG_INFO("playerbots", "[CC] %s releases the mark on %s (%u): %s", tank->GetName().c_str(),
                            mob->GetName().c_str(), mob->GetEntry(), release ? "the pack is dead, kill it" : "no controller left");
            state.mobs[i] = 0;
        }
    }
    if (finished)
        state = CrowdControlMarkPolicy::State();
}

bool PrepareMarks(PlayerbotAI* ai, Unit* skull)
{
    using namespace CrowdControlMarkPolicy;
    Player* tank = ai->GetBot();
    Group* group = tank->GetGroup();
    if (!group || group->isRaidGroup() || !tank->GetMap() || !tank->GetMap()->IsDungeon() ||
        tank->GetMap()->IsRaid() || group->GetTargetIcon(7) != skull->GetGUID() || !skull->ToCreature())
        return false;
    auto& state = ai->ccMarkState;
    if (state.skull == skull->GetGUID())
    {
        unsigned awaited = 0;
        unsigned set = 0;
        bool awaitedMark[MAX_CONTROLS] = {};
        for (unsigned i = 0; i < state.count; ++i)
        {
            Unit* mob = ai->GetUnit(state.mobs[i]);
            if (!mob || !mob->IsAlive() ||
                !AwaitsControl(state.icons[i] == CrowdControlDutyPolicy::SquareIcon,
                               ControllerLaunches(group, state.icons[i], mob)))
                continue;
            awaitedMark[i] = true;
            ++awaited;
            if (mob->HasBreakableByDamageCrowdControlAura())
                ++set;
        }
        long const elapsed = long(time(nullptr)) - state.started;
        if (DropUnsetAtCap(awaited, set, elapsed))
        {
            // The pull goes ahead: a mark whose control has not landed is dropped, so the mob is an ordinary target.
            for (unsigned i = 0; i < state.count; ++i)
            {
                Unit* mob = ai->GetUnit(state.mobs[i]);
                if (!awaitedMark[i] || !mob || mob->HasBreakableByDamageCrowdControlAura())
                    continue;
                if (group->GetTargetIcon(state.icons[i]) == state.mobs[i])
                    group->SetTargetIcon(state.icons[i], tank->GetGUID(), ObjectGuid(uint64(0)), 0);
                SF_LOG_INFO("playerbots", "[CC] %s releases the mark on %s (%u): the control did not land in %u s",
                            tank->GetName().c_str(), mob->GetName().c_str(), mob->GetEntry(), unsigned(CC_WAIT_SECONDS));
                state.mobs[i] = 0;
            }
            return false;
        }
        return WaitsForControls(awaited, set, elapsed);
    }
    // A human who marked anything from star to square has made the control plan; one who set only the skull (and the
    // cross) is led like a player and gets the tank's proposals (BT-715).
    bool human = false;
    bool humanIconMarked = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (Player* member = ref->GetSource())
            human = human || (member->GetSession() && !member->GetSession()->IsBot());
    for (unsigned icon = 0; icon <= LAST_HUMAN_ICON; ++icon)
        if (group->GetTargetIcon(icon))
            humanIconMarked = true;
    if (LeftToHuman(human, humanIconMarked))
    {
        SF_LOG_INFO("playerbots", "[CC] %s leaves the controls to the player: marks from star to square are set",
                    tank->GetName().c_str());
        return false;
    }

    state = State();
    state.skull = skull->GetGUID();
    state.group = group->GetGUID();
    state.started = long(time(nullptr));
    std::list<Unit*> nearby;
    Skyfire::AnyUnfriendlyUnitInObjectRangeCheck check(skull, tank, PACK_RADIUS);
    Skyfire::UnitListSearcher<Skyfire::AnyUnfriendlyUnitInObjectRangeCheck> searcher(skull, nearby, check);
    skull->VisitNearbyObject(PACK_RADIUS, searcher);
    std::vector<Unit*> pack;
    pack.push_back(skull);
    for (Unit* unit : nearby)
        if (unit != skull && unit->ToCreature() && unit->IsAlive() && !unit->IsInCombat() && tank->IsValidAttackTarget(unit))
            pack.push_back(unit);
    if (PackEligible(pack.size()))
    {
        // The centre of the pack members that stand still: the controls go to mobs near it that stay (BT-798).
        Centre centre;
        for (Unit* mob : pack)
            if (!mob->ToCreature() || !PatrolWalks(mob->ToCreature()))
                centre.Add(mob->GetPositionX(), mob->GetPositionY());
        std::vector<Player*> members;
        GuidVector const guids = ai->GetAiObjectContext()->GetValue<GuidVector>("group members")->Get();
        for (BotGuid guid : guids)
            if (Unit* unit = ai->GetUnit(guid))
                if (Player* member = unit->ToPlayer())
                    members.push_back(member);
        uint64 used[MAX_CONTROLS] = {};
        for (Player* member : members)
        {
            if (!CanAdd(state.count, pack.size()))
                break;
            PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
            if (!memberAI || !member->IsAlive() || member->FindMap() != tank->FindMap() ||
                PlayerBotSpec::IsTank(member) || !memberAI->HasStrategy("cc", BOT_STATE_COMBAT))
                continue;
            for (ControlSpell const& spell : ControlSpells)
            {
                if (spell.playerClass != member->getClass() || !member->HasSpell(spell.spellId) || member->HasSpellCooldown(spell.spellId))
                    continue;
                SpellInfo const* info = sSpellMgr->GetSpellInfo(spell.spellId);
                if (!info)
                    continue;
                for (unsigned icon : ControlIcons)
                {
                    if (group->GetTargetIcon(icon) || !CrowdControlDutyPolicy::MatchesMark(icon, spell.policy))
                        continue;
                    bool hasDuty = false;
                    for (unsigned other : ControlIcons)
                        if (Unit* marked = CcDuty::MarkedUnit(ai, group, other))
                            hasDuty = hasDuty || CachedControllerGuid(members, other, marked) == member->GetGUID();
                    if (hasDuty)
                        continue;
                    Pick pick;
                    for (Unit* mob : pack)
                    {
                        Creature* creature = mob->ToCreature();
                        CreatureTemplate const* tmpl = creature ? creature->GetCreatureTemplate() : nullptr;
                        bool immuneEffect = false;
                        for (unsigned effect = 0; effect < MAX_SPELL_EFFECTS; ++effect)
                            if (info->Effects[effect].Mechanic && mob->IsImmunedToSpellEffect(info, effect))
                                immuneEffect = true;
                        bool const eligible = !immuneEffect && mob != skull && creature && tmpl && tmpl->rank != CREATURE_ELITE_WORLDBOSS &&
                            !creature->isWorldBoss() && !creature->IsDungeonBoss() && !AlreadyMarked(group, mob->GetGUID()) &&
                            TypeFits(spell.policy, MarkType(mob), mob->IsInCombat()) && info->CheckTargetCreatureType(mob) &&
                            !mob->IsImmunedToSpell(info) && CachedControllerGuid(members, icon, mob) == member->GetGUID() &&
                            member->GetGUID() != used[0] && member->GetGUID() != used[1];
                        pick.Add(mob->GetGUID(), centre.Distance(mob->GetPositionX(), mob->GetPositionY()), eligible,
                                 IsCaster(creature), creature && PatrolWalks(creature));
                    }
                    if (!pick.guid)
                        continue;
                    Unit* mob = ai->GetUnit(pick.guid);
                    if (!mob)
                        continue;
                    group->SetTargetIcon(icon, tank->GetGUID(), mob->GetGUID(), 0);
                    used[state.count] = member->GetGUID();
                    state.icons[state.count] = icon;
                    state.mobs[state.count++] = mob->GetGUID();
                    char const* name = icon == 3 ? "triangle" : icon == 4 ? "moon" : "square";
                    SF_LOG_INFO("playerbots", "[CC] %s marks %s (%u) %s for %s %s", tank->GetName().c_str(),
                                mob->GetName().c_str(), mob->GetEntry(), name, member->GetName().c_str(), spell.name);
                    break;
                }
                if (state.count && used[state.count - 1] == member->GetGUID())
                    break;
            }
        }
    }
    SF_LOG_INFO("playerbots", "[CC] %s pack of %u at %s: %u controls", tank->GetName().c_str(),
                unsigned(pack.size()), skull->GetName().c_str(), state.count);
    return state.count != 0;
}

Unit* MarkedUnit(PlayerbotAI* botAI, Group* group, unsigned icon)
{
    uint64 const guid = group->GetTargetIcon(icon);
    if (!guid)
        return nullptr;

    Unit* unit = botAI->GetUnit(guid);
    return unit && unit->IsAlive() && AttackersValue::IsPossibleTarget(unit, botAI->GetBot()) ? unit : nullptr;
}

bool SpellFitsTarget(std::string const& spell, Unit* target)
{
    if (!target)
        return false;
    for (ControlSpell const& entry : ControlSpells)
        if (spell == entry.name)
            return TypeFits(entry, target);
    return false;
}

static bool ControllerOf(PlayerbotAI* botAI, Unit* creature, uint64& controller)
{
    Group* group = botAI->GetBot()->GetGroup();
    if (!group || !creature)
        return false;

    for (unsigned const icon : ControlIcons)
        if (group->GetTargetIcon(icon) == creature->GetGUID())
        {
            controller = ControllerGuid(group, icon, creature);
            return true;
        }
    return false;
}

bool InControlRange(Player* bot, Unit* target)
{
    ControlSpell const* spell = OwnSpell(bot, target);
    if (!spell)
        return false;

    float const range = MaxRangeOf(*spell, bot);
    if (range <= 0.0f)
        return true;

    return bot->IsWithinCombatRange(target, range - RangeSlackYards) && bot->IsWithinLOSInMap(target);
}

float ApproachDistance(Player* bot, Unit* target)
{
    ControlSpell const* spell = OwnSpell(bot, target);
    if (!spell)
        return 0.0f;

    // Owner (2026-11-13): Sap walks to melee reach, and only while the mob is not in combat (TypeFits).
    if (spell->policy == CrowdControlDutyPolicy::Spell::Sap)
        return sPlayerbotAIConfig->meleeDistance;

    return std::max(sPlayerbotAIConfig->meleeDistance, MaxRangeOf(*spell, bot) - ApproachMarginYards);
}

float Standoff(Player* bot, Unit* target)
{
    Creature* creature = target->ToCreature();
    return creature ? creature->GetAttackDistance(bot) + CrowdControlMarkPolicy::AGGRO_MARGIN_YARDS : 0.0f;
}

float ReachDistance(Player* bot, Unit* target)
{
    return CrowdControlMarkPolicy::ApproachFor(ApproachDistance(bot, target), bot->GetDistance(target),
                                               bot->IsWithinLOSInMap(target), Standoff(bot, target));
}

bool NeedsApproach(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->GetGroup() || bot->IsInCombat())
        return false;

    Unit* duty = botAI->GetAiObjectContext()->GetValue<Unit*>("cc duty target")->Get();
    return duty && !InControlRange(bot, duty) &&
           (CrowdControlMarkPolicy::CanStepCloser(ApproachDistance(bot, duty), bot->GetDistance(duty),
                                                  bot->IsWithinLOSInMap(duty), Standoff(bot, duty)) ||
            CrowdControlMarkPolicy::SightSearchDue(botAI->ccMarkState.sightSearchedAtMs, getMSTime()));
}

bool IsOtherControllersMark(PlayerbotAI* botAI, Unit* creature)
{
    uint64 controller = 0;
    return ControllerOf(botAI, creature, controller) && controller && controller != botAI->GetBot()->GetGUID();
}

bool IsClaimedMark(PlayerbotAI* botAI, Unit* creature)
{
    uint64 controller = 0;
    return ControllerOf(botAI, creature, controller) && controller;
}

bool IsControlledMark(Group* group, Unit* unit)
{
    if (!group || !unit)
        return false;

    uint64 const guid = unit->GetGUID();
    bool const controlled = unit->HasBreakableByDamageCrowdControlAura();
    for (unsigned const icon : ControlIcons)
        if (group->GetTargetIcon(icon) == guid && CrowdControlDutyPolicy::ProtectedMark(icon, controlled))
            return true;
    return false;
}

Required RequiredTarget(PlayerbotAI* botAI)
{
    Required required;
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (botAI->GetBot()->GetGroup())
    {
        required.target = context->GetValue<Unit*>("cc duty target")->Get();
        if (required.target)
        {
            required.duty = true;
            return required;
        }
    }

    Unit* marked = context->GetValue<Unit*>("rti cc target")->Get();
    if (marked && !IsClaimedMark(botAI, marked))
        required.target = marked;
    return required;
}
}  // namespace CcDuty

Unit* CcDutyTargetValue::Get()
{
    uint32 const now = getMSTime();
    if (!cachedAtMs || now - cachedAtMs >= CcDutyRefreshMs)
    {
        cachedAtMs = now ? now : 1;
        cachedGuid = DutyGuid(botAI);
    }

    Unit* unit = cachedGuid ? botAI->GetUnit(cachedGuid) : nullptr;
    if (!unit || !unit->IsAlive())
        return nullptr;

    // BT-796: what the controller sees of its duty, so a proof run shows why nothing was cast (out of range, out of sight,
    // moving, not in the non-combat engine). One line per DutyDiagMs, before the pull or while the control cannot be cast
    // from here; a controller in range during the fight is the normal case and stays quiet.
    Player* bot = botAI->GetBot();
    if ((!diagAtMs || now - diagAtMs >= CcDuty::DutyDiagMs) && (!bot->IsInCombat() || !CcDuty::InControlRange(bot, unit)))
    {
        diagAtMs = now ? now : 1;
        SF_LOG_INFO("playerbots", "[CC] %s duty %s (%u) dist=%.1f los=%d inRange=%d moving=%d combat=%d ncCc=%d", bot->GetName().c_str(),
                    unit->GetName().c_str(), unit->GetEntry(), bot->GetDistance(unit), bot->IsWithinLOSInMap(unit) ? 1 : 0,
                    CcDuty::InControlRange(bot, unit) ? 1 : 0, bot->isMoving() ? 1 : 0, bot->IsInCombat() ? 1 : 0,
                    botAI->HasStrategy("cc", BOT_STATE_NON_COMBAT) ? 1 : 0);
    }
    return unit;
}

Unit* CcDutyTargetValue::Calculate() { return botAI->GetUnit(DutyGuid(botAI)); }
