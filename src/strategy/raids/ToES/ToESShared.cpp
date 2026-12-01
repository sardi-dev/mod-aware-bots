/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "ToESShared.h"

#include "AttackActions.h"
#include "ChooseTargetActions.h"
#include "GenericSpellActions.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "RaidBotHelpers.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

using namespace ToESPolicy;

namespace
{
// The shared turn clocks of the two dispels
struct DispelClock
{
    unsigned long long cleansingMs = 0;
    unsigned long long prisonMs = 0;

    unsigned long long& Of(ToES::DispelTurn turn)
    {
        return turn == ToES::DispelTurn::CleansingWaters ? cleansingMs : prisonMs;
    }
};

RaidBotHelpers::InstanceStateStore<DispelClock>& DispelClocks()
{
    static RaidBotHelpers::InstanceStateStore<DispelClock> clocks;
    return clocks;
}

bool GroupMemberBelow(Player* bot, uint32 healthPct)
{
    Group* group = bot->GetGroup();
    if (!group)
        return bot->IsAlive() && bot->GetHealthPct() < healthPct;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->GetMapId() == bot->GetMapId() && member->GetHealthPct() < healthPct)
            return true;
    }
    return false;
}
}  // namespace

// The scan reads "nearest npcs" (sight distance), which covers the terrace rooms from where the bots stand; every
// list is filtered by entry, so a creature of another encounter is never picked up.
ToES::Scene const& ToES::Scan(PlayerbotAI* botAI)
{
    struct Cache
    {
        Player* bot = nullptr;
        uint32 ms = 0;
        Scene scene;
    };
    static thread_local Cache cache;

    uint32 const now = getMSTime();
    if (cache.bot == botAI->GetBot() && cache.ms == now)
        return cache.scene;

    cache.bot = botAI->GetBot();
    cache.ms = now;
    cache.scene = Scene();
    Scene& scene = cache.scene;
    scene.bot = botAI->GetBot();

    AiObjectContext* context = botAI->GetAiObjectContext();
    GuidVector npcs = AI_VALUE(GuidVector, "nearest npcs");
    for (BotGuid const& npc : npcs)
    {
        Unit* unit = botAI->GetUnit(npc);
        if (!unit || !unit->IsAlive())
            continue;

        switch (unit->GetEntry())
        {
            case NPC_KAOLAN:
                scene.kaolan = unit;
                break;
            case NPC_REGAIL:
                scene.regail = unit;
                break;
            case NPC_ASANI:
                scene.asani = unit;
                break;
            case NPC_CORRUPTED_WATERS:
                scene.corruptedWaters = unit;
                break;
            case NPC_DEFILED_GROUND:
                scene.defiledGrounds.push_back(unit);
                break;
            case NPC_TSULONG:
                scene.tsulong = unit;
                break;
            case NPC_SUNBEAM:
                scene.sunbeams.push_back(unit);
                break;
            case NPC_UNSTABLE_SHA:
                scene.unstableSha.push_back(unit);
                break;
            case NPC_EMBODIED_TERROR:
                scene.terrors.push_back(unit);
                break;
            case NPC_FRIGHT_SPAWN:
                scene.frightSpawns.push_back(unit);
                break;
            case NPC_LEI_SHI:
                scene.leiShi = unit;
                break;
            case NPC_ANIMATED_PROTECTOR:
                scene.animatedProtectors.push_back(unit);
                break;
            case NPC_SHA_OF_FEAR:
                scene.sha = unit;
                break;
            case NPC_PURE_LIGHT:
                scene.pureLight = unit;
                break;
            case NPC_YANG_GUOSHI:
            case NPC_JINLUN_KUN:
            case NPC_CHENG_KANG:
                scene.bowmen.push_back(unit);
                break;
            case NPC_RETURN_TO_TERRACE:
                scene.returnPoints.push_back(unit);
                break;
            default:
                break;
        }
    }
    return scene;
}

bool ToES::Attackable(Player* bot, Unit* unit)
{
    uint32 const untouchable = UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_IMMUNE_TO_PC;
    return unit && unit->IsAlive() && unit->IsHostileTo(bot) && !unit->HasFlag(UNIT_FIELD_FLAGS, untouchable);
}

bool ToES::IsDamageDealer(Player* bot)
{
    return PlayerBotSpec::IsDps(bot) && !PlayerBotSpec::IsTank(bot) && !PlayerBotSpec::IsHeal(bot);
}

uint32 ToES::AuraStacks(Unit* unit, uint32 spellId)
{
    Aura* aura = unit ? unit->GetAura(spellId) : nullptr;
    return aura ? aura->GetStackAmount() : 0;
}

bool ToES::SomeoneNeedsHeal(Player* bot)
{
    return GroupMemberBelow(bot, sPlayerbotAIConfig->lowHealth);
}

bool ToES::SomeoneCritical(Player* bot)
{
    return GroupMemberBelow(bot, sPlayerbotAIConfig->criticalHealth);
}

std::vector<Player*> ToES::OtherMembers(Player* bot)
{
    std::vector<Player*> members;
    Group* group = bot->GetGroup();
    if (!group)
        return members;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && member->GetMapId() == bot->GetMapId())
            members.push_back(member);
    }
    return members;
}

Point ToES::PointOf(Unit const* unit)
{
    return {unit->GetPositionX(), unit->GetPositionY()};
}

bool ToES::Taunt(PlayerbotAI* botAI, Unit* target)
{
    switch (botAI->GetBot()->getClass())
    {
        case CLASS_WARRIOR:
            return botAI->CastSpell("taunt", target);
        case CLASS_PALADIN:
            return botAI->CastSpell("reckoning", target);
        case CLASS_DEATH_KNIGHT:
            return botAI->CastSpell("dark command", target);
        case CLASS_DRUID:
            return botAI->CastSpell("growl", target);
        case CLASS_MONK:
            return botAI->CastSpell("provoke", target);
        default:
            return false;
    }
}

// Spells that hit an area, by the name the bot's spell book knows. A class with none of them has no area attack.
char const* const ToES::AREA_SPELL_NAMES[] = {
    "blizzard",       "flamestrike",       "arcane explosion", "rain of fire", "holy nova",       "hurricane",
    "starfall",       "thrash",            "swipe",            "whirlwind",    "consecration",    "death and decay",
    "blood boil",     "fan of knives",     "earthquake",       "divine storm", "spinning crane kick",
    "rushing jade wind", "explosive trap"};
uint32 const ToES::AREA_SPELL_NAME_COUNT = sizeof(ToES::AREA_SPELL_NAMES) / sizeof(ToES::AREA_SPELL_NAMES[0]);

// Spells that remove a magic buff from an enemy: Purge, Dispel Magic, Spellsteal, Tranquilizing Shot
char const* const ToES::ENEMY_DISPEL_NAMES[] = {"purge", "dispel magic", "spellsteal", "tranquilizing shot"};
uint32 const ToES::ENEMY_DISPEL_NAME_COUNT = sizeof(ToES::ENEMY_DISPEL_NAMES) / sizeof(ToES::ENEMY_DISPEL_NAMES[0]);

char const* const ToES::FRIENDLY_CLEANSE_NAMES[] = {"purify", "cleanse", "purify spirit", "nature's cure", "detox"};
uint32 const ToES::FRIENDLY_CLEANSE_NAME_COUNT =
    sizeof(ToES::FRIENDLY_CLEANSE_NAMES) / sizeof(ToES::FRIENDLY_CLEANSE_NAMES[0]);

char const* const ToES::DAY_HEAL_NAMES[] = {"flash heal", "surging mist", "healing surge", "flash of light",
                                            "regrowth",   "healing touch", "holy light",    "heal"};
uint32 const ToES::DAY_HEAL_NAME_COUNT = sizeof(ToES::DAY_HEAL_NAMES) / sizeof(ToES::DAY_HEAL_NAMES[0]);

char const* const ToES::THRASH_DEFENSIVE_NAMES[] = {"shield block", "divine protection", "icebound fortitude",
                                                    "savage defense", "fortifying brew"};
uint32 const ToES::THRASH_DEFENSIVE_NAME_COUNT =
    sizeof(ToES::THRASH_DEFENSIVE_NAMES) / sizeof(ToES::THRASH_DEFENSIVE_NAMES[0]);

char const* ToES::CastableName(PlayerbotAI* botAI, char const* const* names, uint32 count, Unit* target)
{
    for (uint32 i = 0; i < count; ++i)
        if (botAI->CanCastSpell(names[i], target))
            return names[i];
    return nullptr;
}

bool ToES::DispelTurnOpen(Player* bot, DispelTurn turn)
{
    DispelClock& clock = DispelClocks().Get(bot->GetInstanceId());
    return DispelTurnReady(getMSTime(), clock.Of(turn));
}

bool ToES::ClaimDispelTurn(Player* bot, DispelTurn turn)
{
    DispelClock& clock = DispelClocks().Get(bot->GetInstanceId());
    unsigned long long const now = getMSTime();
    if (!DispelTurnReady(now, clock.Of(turn)))
        return false;

    clock.Of(turn) = now;
    return true;
}

float ToES::BeamScale(Unit* sunbeam)
{
    return sunbeam->GetObjectScale();
}

uint32 ToES::OthersInBeam(Player* bot, Unit* sunbeam)
{
    float const scale = BeamScale(sunbeam);
    uint32 inside = 0;
    for (Player* member : OtherMembers(bot))
        if (InsideBeam(member->GetExactDist2d(sunbeam), scale))
            ++inside;
    return inside;
}

Unit* ToES::WantedProtector(Scene const& scene)
{
    Player* bot = scene.bot;
    unsigned const entry = NextProtector(Attackable(bot, scene.kaolan), Attackable(bot, scene.regail),
                                         Attackable(bot, scene.asani));
    switch (entry)
    {
        case NPC_KAOLAN:
            return scene.kaolan;
        case NPC_REGAIL:
            return scene.regail;
        case NPC_ASANI:
            return scene.asani;
        default:
            return nullptr;
    }
}

Unit* ToES::WantedCorruptedWaters(Scene const& scene)
{
    return Attackable(scene.bot, scene.corruptedWaters) ? scene.corruptedWaters : nullptr;
}

Unit* ToES::BuffedProtector(Scene const& scene)
{
    for (Unit* protector : {scene.kaolan, scene.regail, scene.asani})
        if (protector && protector->HasAura(SPELL_CLEANSING_WATERS))
            return protector;
    return nullptr;
}

Player* ToES::StunnedMember(Player* bot)
{
    if (bot->HasAura(SPELL_LIGHTNING_PRISON))
        return nullptr;  // a stunned healer cannot cast; the others dispel it

    Player* nearest = nullptr;
    for (Player* member : OtherMembers(bot))
        if (member->HasAura(SPELL_LIGHTNING_PRISON) &&
            (!nearest || bot->GetExactDist2d(member) < bot->GetExactDist2d(nearest)))
            nearest = member;
    return nearest;
}

Unit* ToES::NearestDefiledGround(Scene const& scene, Player* bot)
{
    Unit* nearest = nullptr;
    for (Unit* ground : scene.defiledGrounds)
    {
        float const distance = bot->GetExactDist2d(ground);
        if (LeaveDefiledGround(distance) && (!nearest || distance < bot->GetExactDist2d(nearest)))
            nearest = ground;
    }
    return nearest;
}

TsulongPhase ToES::TsulongPhaseOf(Scene const& scene)
{
    if (!scene.tsulong)
        return TsulongPhase::Unknown;
    return PhaseOf(scene.tsulong->HasAura(SPELL_SHA_ACTIVE), scene.tsulong->HasAura(SPELL_GOLD_ACTIVE));
}

Unit* ToES::NearestSunbeam(Scene const& scene, Player* bot)
{
    Unit* nearest = nullptr;
    for (Unit* beam : scene.sunbeams)
        if (!nearest || bot->GetExactDist2d(beam) < bot->GetExactDist2d(nearest))
            nearest = beam;
    return nearest;
}

Unit* ToES::WantedUnstableSha(Scene const& scene)
{
    if (!scene.tsulong)
        return nullptr;

    Unit* closest = nullptr;
    for (Unit* sha : scene.unstableSha)
    {
        if (!Attackable(scene.bot, sha))
            continue;

        if (!closest || sha->GetExactDist2d(scene.tsulong) < closest->GetExactDist2d(scene.tsulong))
            closest = sha;
    }
    return closest;
}

Unit* ToES::AttackableTerror(Scene const& scene, Player* bot)
{
    for (Unit* terror : scene.terrors)
        if (Attackable(bot, terror))
            return terror;
    return nullptr;
}

Unit* ToES::WantedTerrorTarget(Scene const& scene, Player* bot)
{
    for (Unit* spawn : scene.frightSpawns)
        if (Attackable(bot, spawn))
            return spawn;
    return AttackableTerror(scene, bot);
}

Point ToES::TerrorSpot(Scene const& scene)
{
    return PointAlong(PointOf(scene.tsulong), scene.tsulong->GetOrientation(), TERROR_DISTANCE);
}

Point ToES::FrontSpot(Scene const& scene)
{
    return PointAlong(PointOf(scene.tsulong), scene.tsulong->GetOrientation(), HEALER_FRONT_DISTANCE);
}

bool ToES::LeiShiHasAura(Scene const& scene, uint32 spellId)
{
    return scene.leiShi && scene.leiShi->HasAura(spellId);
}

// The protectors that wait are flagged untouchable until the shield calls them; Attackable skips those.
Unit* ToES::WantedAnimatedProtector(Scene const& scene, Player* bot)
{
    Unit* weakest = nullptr;
    for (Unit* protector : scene.animatedProtectors)
        if (Attackable(bot, protector) && (!weakest || protector->GetHealthPct() < weakest->GetHealthPct()))
            weakest = protector;
    return weakest;
}

Unit* ToES::ProtectorLoose(Scene const& scene, Player* bot)
{
    for (Unit* protector : scene.animatedProtectors)
        if (Attackable(bot, protector) && protector->GetVictim() != bot)
            return protector;
    return nullptr;
}

bool ToES::ChampionExists(Player* bot)
{
    if (bot->HasAura(SPELL_CHAMPION_OF_THE_LIGHT))
        return true;

    for (Player* member : OtherMembers(bot))
        if (member->HasAura(SPELL_CHAMPION_OF_THE_LIGHT))
            return true;
    return false;
}

Unit* ToES::AttackableBowman(Scene const& scene, Player* bot)
{
    for (Unit* bowman : scene.bowmen)
        if (Attackable(bot, bowman))
            return bowman;
    return nullptr;
}

// The return point is untouchable until the crossbowman dies (npc_sha_of_fear_bowman::JustDied)
Unit* ToES::UsableReturnPoint(Scene const& scene, Player* bot)
{
    for (Unit* point : scene.returnPoints)
    {
        bool const lit = !point->HasFlag(UNIT_FIELD_FLAGS, UNIT_FLAG_NOT_SELECTABLE);
        if (lit && bot->GetExactDist2d(point) < SHRINE_RETURN_REACH)
            return point;
    }
    return nullptr;
}

ToES::ActionKind ToES::KindOf(PlayerbotAI* botAI, Action* action)
{
    ActionKind kind;
    if (dynamic_cast<AttackAction*>(action))
        kind.harmful = true;

    if (dynamic_cast<DpsAoeAction*>(action))
    {
        kind.harmful = true;
        kind.area = true;
    }

    if (CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action))
    {
        AiObjectContext* context = botAI->GetAiObjectContext();
        uint32 const spellId = AI_VALUE2(uint32, "spell id", cast->getSpell());
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (info && !info->IsPositive())
        {
            kind.harmful = true;
            kind.area = info->IsTargetingArea();
        }
    }
    return kind;
}

bool ToES::HasFocusTarget(Scene const& scene, Player* bot)
{
    if (scene.ProtectorsEngaged() && (WantedCorruptedWaters(scene) || WantedProtector(scene)))
        return true;

    if (WantedUnstableSha(scene))
        return true;

    if (TsulongPhaseOf(scene) == TsulongPhase::Day && WantedTerrorTarget(scene, bot))
        return true;

    if (LeiShiHasAura(scene, SPELL_PROTECT) && WantedAnimatedProtector(scene, bot))
        return true;

    return !PlayerBotSpec::IsHeal(bot) && AttackableBowman(scene, bot);
}
