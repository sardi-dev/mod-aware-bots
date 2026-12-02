/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Alt bots learn at a class trainer like a player (BotTraining.h).
 */

#include "BotTraining.h"

#include "BotFactory.h"
#include "BotProfessionProgress.h"
#include "NewRpgSpawnIndex.h"
#include "ProfessionTrainerPolicy.h"
#include "BotGuid.h"
#include "BudgetValues.h"
#include "Config.h"
#include "Creature.h"
#include "DBCStores.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

#include <cmath>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    bool IsClassTrainerFor(CreatureTemplate const& info, uint8 classId)
    {
        return info.trainer_type == TRAINER_TYPE_CLASS && info.trainer_class == classId;
    }

    // Every class trainer template, by the class it trains.
    std::unordered_map<uint8, std::vector<CreatureTemplate const*>> BuildClassTrainers()
    {
        std::unordered_map<uint8, std::vector<CreatureTemplate const*>> trainers;
        for (auto const& [entry, info] : *sObjectMgr->GetCreatureTemplates())
            if (info.trainer_type == TRAINER_TYPE_CLASS && info.trainer_class && sObjectMgr->GetNpcTrainerSpells(entry))
                trainers[uint8(info.trainer_class)].push_back(&info);
        return trainers;
    }

    std::vector<CreatureTemplate const*> const& ClassTrainers(uint8 classId)
    {
        // Built on first use, after the world has loaded its templates; static initialisation is thread-safe.
        static std::unordered_map<uint8, std::vector<CreatureTemplate const*>> const trainers = BuildClassTrainers();
        static std::vector<CreatureTemplate const*> const none;
        auto const itr = trainers.find(classId);
        return itr != trainers.end() ? itr->second : none;
    }

    // A profession trainer lists hundreds of recipes, and the trigger asks every tick, so the answer is kept for a few
    // seconds per bot (as BotShopping does for vendors). Bots update on the map threads, so the cache is locked.
    constexpr uint32 TRAINER_CACHE_MS = 5000;

    struct CachedTrainer
    {
        uint32 time;
        uint64 trainer;
    };

    std::mutex sCacheLock;
    std::unordered_map<uint64, CachedTrainer> sTrainerCache;

    // BT-197: a random bot also learns its professions at a trade skill trainer, paying like a player; alt bots keep to
    // their class trainer.
    bool TrainsBotAt(CreatureTemplate const& info, Player* bot)
    {
        if (IsClassTrainerFor(info, bot->getClass()))
            return true;
        if (!sRandomPlayerbotMgr->IsRandomBot(bot))
            return false;
        // BT-218: riding, flight licences and Cold Weather Flying come from riding trainers (a racial one teaches its
        // own race only), paid like any trainer spell.
        if (info.trainer_type == TRAINER_TYPE_MOUNTS)
            return !info.trainer_race || info.trainer_race == bot->getRace();
        // BT-778: the apprentice trainer is a plain trainer without a class (trainer type 0), so the template alone does not
        // call it a profession trainer; what it may teach a random bot is decided per spell (BotFactory::MayLearnTrainerSpell).
        return BotProfessionProgress::ProfessionTrainerFor(BotTraining::EarnFirstRanks(),
                                                           info.trainer_type == TRAINER_TYPE_TRADESKILLS,
                                                           info.trainer_type == TRAINER_TYPE_CLASS, info.trainer_class);
    }

    // BT-778: the profession first ranks. One spawn row per trainer that teaches a primary profession, built once from the
    // world data (the trainer lists with their references resolved are the core's own); bots only read it afterwards.
    std::vector<ProfessionTrainerPolicy::Spawn> BuildProfessionTrainers()
    {
        std::vector<ProfessionTrainerPolicy::Spawn> spawns;
        std::unordered_map<uint32, std::pair<uint32, uint32>> kinds;  // entry -> skills mask, lowest level
        for (auto const& row : sObjectMgr->GetAllCreatureData())
        {
            CreatureData const& data = row.second;
            CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(data.id);
            if (!data.dbData || data.phaseid || data.phaseGroup || !RpgSpawnIndex::OpenWorld(data.mapid) || !creature ||
                !((creature->npcflag | data.npcflag) & UNIT_NPC_FLAG_TRAINER))
                continue;

            auto kind = kinds.find(data.id);
            if (kind == kinds.end())
            {
                std::pair<uint32, uint32> found(0, 0);
                if (TrainerSpellData const* list = sObjectMgr->GetNpcTrainerSpells(data.id))
                    for (auto const& entry : list->spellList)
                    {
                        // Only a first rank (no skill asked) counts: a trainer of higher ranks only is no goal for a far walk
                        if (entry.second.reqSkillValue)
                            continue;
                        if (uint32 const skill = BotFactory::TrainerSpellProfession(&entry.second))
                            if (uint32 const bit = ProfessionTrainerPolicy::SkillBit(skill))
                            {
                                found.second = found.first ? std::min(found.second, entry.second.reqLevel) : entry.second.reqLevel;
                                found.first |= bit;
                            }
                    }
                kind = kinds.emplace(data.id, found).first;
            }
            if (!kind->second.first)
                continue;

            ProfessionTrainerPolicy::Spawn spawn;
            spawn.entry = data.id;
            spawn.map = data.mapid;
            spawn.x = data.posX;
            spawn.y = data.posY;
            spawn.z = data.posZ;
            spawn.skills = kind->second.first;
            spawn.faction = creature->faction_A;
            spawn.minLevel = kind->second.second;
            spawns.push_back(spawn);
        }
        return spawns;
    }

    std::vector<ProfessionTrainerPolicy::Spawn> const& ProfessionTrainers()
    {
        static std::vector<ProfessionTrainerPolicy::Spawn> const spawns = BuildProfessionTrainers();
        return spawns;
    }

    struct FirstRankState
    {
        bool tried = false;
        uint32 lastTryMs = 0;
        uint32 gapMs = ProfessionTrainerPolicy::TRY_GAP_MS;
        uint32 cachedAtMs = 0;
        bool cached = false;
        uint32 skill = 0;
    };

    constexpr uint32 FIRST_RANK_CACHE_MS = 60000;
    std::mutex sFirstRankLock;
    std::unordered_map<uint64, FirstRankState> sFirstRank;

    // Learnable now (level, prerequisites, known spells, free profession slots; money is not checked) and, at a trade
    // skill trainer, one of the bot's own professions (BotFactory::MayLearnTrainerSpell).
    bool Teachable(Player* bot, TrainerSpellData const* spells, TrainerSpell const& trainerSpell)
    {
        return bot->GetTrainerSpellState(&trainerSpell) == TRAINER_SPELL_GREEN &&
               BotFactory::MayLearnTrainerSpell(bot, spells, &trainerSpell);
    }

    uint32 CountGreen(Player* bot, TrainerSpellData const* spells)
    {
        uint32 count = 0;
        for (auto const& [spellId, trainerSpell] : spells->spellList)
            if (Teachable(bot, spells, trainerSpell))
                ++count;
        return count;
    }
}

// Read once on first use, like the other trainer settings (TrainerAction.cpp), to keep PlayerbotAIConfig.h unchanged.
bool BotTraining::Enabled()
{
    static bool const enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.AltBotsVisitTrainers", true);
    return enabled;
}

bool BotTraining::EarnFirstRanks()
{
    static bool const enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.RandomBotsEarnFirstRanks", false);
    return enabled;
}

bool BotTraining::RandomBotsEnabled()
{
    static bool const enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.RandomBotsVisitTrainers", true);
    return enabled;
}

bool BotTraining::EnabledFor(Player* bot)
{
    return sRandomPlayerbotMgr->IsRandomBot(bot) ? RandomBotsEnabled() : Enabled();
}

float BotTraining::Range()
{
    static float const range = sConfigMgr->GetFloatDefault("AiPlayerbot.AltBotTrainerRange", 100.0f);
    return range;
}

uint32 BotTraining::CountLearnable(Player* bot)
{
    // Only trainers of the bot's own side: the other faction's portal spells are listed too, and it cannot reach them.
    FactionTemplateEntry const* botFaction = bot->GetFactionTemplateEntry();
    if (!botFaction)
        return 0;

    std::unordered_set<uint32> learnable;
    for (CreatureTemplate const* info : ClassTrainers(bot->getClass()))
    {
        FactionTemplateEntry const* trainerFaction = sFactionTemplateStore.LookupEntry(info->faction_A);
        if (!trainerFaction || !trainerFaction->IsFriendlyTo(*botFaction))
            continue;

        for (auto const& [spellId, trainerSpell] : sObjectMgr->GetNpcTrainerSpells(info->Entry)->spellList)
            if (bot->GetTrainerSpellState(&trainerSpell) == TRAINER_SPELL_GREEN)
                learnable.insert(spellId);
    }
    return uint32(learnable.size());
}

Creature* BotTraining::FindNearbyTrainer(PlayerbotAI* botAI, Player* bot)
{
    uint32 const now = getMSTime();
    {
        std::lock_guard<std::mutex> guard(sCacheLock);
        auto const itr = sTrainerCache.find(bot->GetGUID());
        if (itr != sTrainerCache.end() && getMSTimeDiff(itr->second.time, now) < TRAINER_CACHE_MS)
        {
            Creature* trainer = itr->second.trainer ? botAI->GetCreature(BotGuid(itr->second.trainer)) : nullptr;
            return trainer && trainer->IsAlive() ? trainer : nullptr;
        }
    }

    Creature* nearest = nullptr;
    float nearestDist = Range();
    for (BotGuid const guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest npcs")->Get())
    {
        Creature* creature = botAI->GetCreature(guid);
        if (!creature || !creature->IsAlive() || !creature->IsTrainer() || bot->IsHostileTo(creature))
            continue;

        CreatureTemplate const* info = creature->GetCreatureTemplate();
        if (!info || !TrainsBotAt(*info, bot))
            continue;

        float const dist = bot->GetDistance(creature);
        if (dist > nearestDist)
            continue;

        TrainerSpellData const* spells = sObjectMgr->GetNpcTrainerSpells(creature->GetEntry());
        if (!spells || !CountGreen(bot, spells))
            continue;

        nearest = creature;
        nearestDist = dist;
    }

    std::lock_guard<std::mutex> guard(sCacheLock);
    sTrainerCache[bot->GetGUID()] = { now, nearest ? uint64(nearest->GetGUID()) : 0 };
    return nearest;
}

void BotTraining::Forget(Player* bot)
{
    std::lock_guard<std::mutex> guard(sCacheLock);
    sTrainerCache.erase(bot->GetGUID());
}

uint32 BotTraining::CountLearnableAt(Player* bot, Creature* trainer)
{
    TrainerSpellData const* spells = sObjectMgr->GetNpcTrainerSpells(trainer->GetEntry());
    return spells ? CountGreen(bot, spells) : 0;
}

uint32 BotTraining::LearnAffordable(PlayerbotAI* botAI, Player* bot, Creature* trainer)
{
    TrainerSpellData const* spells = sObjectMgr->GetNpcTrainerSpells(trainer->GetEntry());
    if (!spells)
        return 0;

    float const discount = bot->GetReputationPriceDiscount(trainer);
    uint32 learned = 0;
    for (auto const& [spellId, trainerSpell] : spells->spellList)
    {
        if (!Teachable(bot, spells, trainerSpell) || !sSpellMgr->GetSpellInfo(trainerSpell.spell))
            continue;

        // BT-778: a first rank is a skill the bot does not have yet; asked before the learn, which adds the skill.
        uint32 const firstRankSkill = EarnFirstRanks() && sRandomPlayerbotMgr->IsRandomBot(bot) ?
            BotFactory::TrainerSpellProfession(&trainerSpell) : 0;
        bool const firstRank = firstRankSkill && !bot->HasSkill(firstRankSkill);

        // The money a player would keep for repairs and travel stays untouched, as in TrainerAction::Learn. A first rank
        // (10 copper) is paid from the bot's own money whatever the reserve says (ProfessionTrainerPolicy::Affordable).
        uint32 const cost = uint32(std::floor(trainerSpell.spellCost * discount));
        uint64 const freeMoney = firstRank ? bot->GetMoney() : uint64(botAI->GetAiObjectContext()->GetValue<uint32>("free money for",
            int32(NeedMoneyFor::spells))->Get());
        if (freeMoney < cost)
            continue;

        bot->ModifyMoney(-int64(cost));
        // The branch the core's own trainer handler takes (Handlers/NPCHandler.cpp).
        if (trainerSpell.IsCastable())
            bot->CastSpell(bot, trainerSpell.spell, true);
        else
            bot->learnSpell(trainerSpell.spell, false);
        ++learned;

        // BT-778: one line for each first rank a random bot buys, to count them after the switch goes on.
        if (firstRank)
            SF_LOG_INFO("playerbots", "[PROFESSION] %s level=%u learns skill=%u spell=%u from %s for %u copper",
                        bot->GetName().c_str(), uint32(bot->getLevel()), firstRankSkill, trainerSpell.spell,
                        trainer->GetName().c_str(), cost);
    }
    return learned;
}

// BT-778 -------------------------------------------------------------------------------------------------------------

uint32 BotTraining::FirstRankWanted(PlayerbotAI* /*botAI*/, Player* bot)
{
    if (!EarnFirstRanks() || !RandomBotsEnabled() || !sRandomPlayerbotMgr->IsRandomBot(bot) || !bot->IsAlive() ||
        bot->InBattleground() || bot->InArena() || bot->GetMap()->Instanceable())
        return 0;

    uint32 const now = getMSTime();
    {
        std::lock_guard<std::mutex> guard(sFirstRankLock);
        FirstRankState& state = sFirstRank[bot->GetGUID()];
        if (!ProfessionTrainerPolicy::TryDue(state.tried, state.lastTryMs, now, state.gapMs))
            return 0;
        if (state.cached && ProfessionTrainerPolicy::ElapsedMs(state.cachedAtMs, now) < FIRST_RANK_CACHE_MS)
            return state.skill;
    }

    uint32 const first = uint32(sRandomPlayerbotMgr->GetValue(bot, "firstSkill"));
    uint32 const second = uint32(sRandomPlayerbotMgr->GetValue(bot, "secondSkill"));
    BotProfessionProgress::StoredPair const pair = { first, ProfessionTrainerPolicy::SkillBit(first) != 0, second,
                                                     ProfessionTrainerPolicy::SkillBit(second) != 0 };
    uint32 skill = ProfessionTrainerPolicy::WantedSkill(pair, bot->HasSkill(first), bot->HasSkill(second),
                                                        bot->GetFreePrimaryProfessionPoints());
    if (skill)
    {
        if (!ProfessionTrainerPolicy::Affordable(bot->GetMoney()))
            skill = 0;
    }

    std::lock_guard<std::mutex> guard(sFirstRankLock);
    FirstRankState& state = sFirstRank[bot->GetGUID()];
    state.cached = true;
    state.cachedAtMs = now;
    state.skill = skill;
    return skill;
}

bool BotTraining::TeachesFirstRank(Player* bot, Creature* trainer, uint32 skill)
{
    TrainerSpellData const* spells = sObjectMgr->GetNpcTrainerSpells(trainer->GetEntry());
    if (!spells || !skill)
        return false;

    for (auto const& [spellId, trainerSpell] : spells->spellList)
        if (BotFactory::TrainerSpellProfession(&trainerSpell) == skill && Teachable(bot, spells, trainerSpell))
            return true;
    return false;
}

bool BotTraining::FindFarTrainer(Player* bot, uint32 skill, uint32& mapId, float& x, float& y, float& z, uint32& entry)
{
    FactionTemplateEntry const* botFaction = bot->GetFactionTemplateEntry();
    if (!botFaction)
        return false;

    auto const& spawns = ProfessionTrainers();
    uint32 const level = bot->getLevel();
    int const pick = ProfessionTrainerPolicy::NearestSpawn(
        spawns, bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), skill,
        ProfessionTrainerPolicy::FAR_TRAINER_YARDS, [&](ProfessionTrainerPolicy::Spawn const& spawn) {
            FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(spawn.faction);
            return spawn.minLevel <= level && faction && faction->IsFriendlyTo(*botFaction);
        });
    if (pick < 0)
        return false;

    ProfessionTrainerPolicy::Spawn const& spawn = spawns[size_t(pick)];
    mapId = spawn.map;
    x = spawn.x;
    y = spawn.y;
    z = spawn.z;
    entry = spawn.entry;
    return true;
}

void BotTraining::ClearFirstRankTry(Player* bot)
{
    std::lock_guard<std::mutex> guard(sFirstRankLock);
    FirstRankState& state = sFirstRank[bot->GetGUID()];
    state.tried = false;
    state.cached = false;
}

void BotTraining::NoteFirstRankTry(Player* bot, bool noTrainerFound)
{
    std::lock_guard<std::mutex> guard(sFirstRankLock);
    FirstRankState& state = sFirstRank[bot->GetGUID()];
    state.tried = true;
    state.lastTryMs = getMSTime();
    state.gapMs = noTrainerFound ? ProfessionTrainerPolicy::NO_TRAINER_GAP_MS : ProfessionTrainerPolicy::TRY_GAP_MS;
    state.cached = false;
}
