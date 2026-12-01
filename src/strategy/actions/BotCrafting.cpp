/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Alt bots craft their gear upgrades like a player (BotCrafting.h).
 */

#include "BotCrafting.h"

#include "BotAuctionPolicy.h"
#include "BotSkillGrants.h"
#include "NewRpgSpawnIndex.h"
#include "ProfessionTrainerPolicy.h"
#include "CellImpl.h"
#include "Config.h"
#include "DBCStores.h"
#include "Event.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "ItemVisitors.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"
#include "SkillCraftPolicy.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

#include <algorithm>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
    // A bot's recipe list changes rarely; between checks its bags and position may change, so the answer is kept
    // only this long.
    constexpr uint32 RECIPE_CACHE_MS = 30000;

    struct CachedRecipe
    {
        uint32 time;
        uint32 spellId;
    };

    // Bots update on the map threads, so the cache is shared and locked.
    std::mutex sLock;
    std::unordered_map<uint64, CachedRecipe> sCache;

    // The gear item a recipe makes, or 0.
    uint32 CraftedGear(SpellInfo const* spellInfo)
    {
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            if (spellInfo->Effects[i].Effect != SPELL_EFFECT_CREATE_ITEM || !spellInfo->Effects[i].ItemType)
                continue;

            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(spellInfo->Effects[i].ItemType);
            if (proto && (proto->Class == ITEM_CLASS_WEAPON || proto->Class == ITEM_CLASS_ARMOR))
                return proto->ItemId;
        }
        return 0;
    }

    bool HasReagents(Player* bot, SpellInfo const* spellInfo)
    {
        bool needsReagent = false;
        for (uint8 i = 0; i < MAX_SPELL_REAGENTS; ++i)
        {
            if (spellInfo->Reagent[i] <= 0 || !spellInfo->ReagentCount[i])
                continue;
            needsReagent = true;
            if (!bot->HasItemCount(uint32(spellInfo->Reagent[i]), spellInfo->ReagentCount[i]))
                return false;
        }
        // A trade skill recipe always takes reagents; anything else is not crafting.
        return needsReagent;
    }

    uint32 SearchRecipes(PlayerbotAI* botAI, Player* bot)
    {
        for (auto const& entry : bot->GetSpellMap())
        {
            if (entry.second->state == PLAYERSPELL_REMOVED || !entry.second->active || entry.second->disabled)
                continue;

            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(entry.first);
            if (!spellInfo)
                continue;

            uint32 const itemId = CraftedGear(spellInfo);
            if (!itemId || !HasReagents(bot, spellInfo))
                continue;

            ItemUsage const usage =
                botAI->GetAiObjectContext()->GetValue<ItemUsage>("item usage", std::to_string(itemId))->Get();
            if (usage != ITEM_USAGE_EQUIP && usage != ITEM_USAGE_REPLACE)
                continue;

            // The core's own check: skill, anvil or forge nearby, tools, cooldown.
            if (botAI->CanCastSpell(entry.first, bot, true))
                return entry.first;
        }
        return 0;
    }

    // BT-776: the recipes a random bot may make to raise a skill, from the skill line abilities of the client data. Built
    // once on first use (like the recipe uses of BotSale.cpp), then read-only: bots update on several map threads.
    struct Reagent
    {
        uint32 item;
        uint32 count;
    };

    struct RecipeRow
    {
        uint32 skill = 0;
        uint32 required = 0;
        uint32 yellowFrom = 0;
        uint32 greyFrom = 0;
        uint32 focus = 0;
        uint32 reagentUnits = 0;
        std::vector<Reagent> reagents;
        std::vector<uint32> tools;
    };

    // The skills a bot raises by making things: the crafting professions, Cooking and First Aid, and Mining (smelting).
    bool IsRecipeSkill(uint32 skill)
    {
        using namespace BotAuctionPolicy;
        return IsCraftingSkill(skill) || skill == Skill::COOKING || skill == Skill::FIRST_AID || skill == Skill::MINING;
    }

    // A recipe that makes an item from reagents and nothing else: no enchanting of a target, no long cooldown.
    bool IsPlainCraft(SpellInfo const* spellInfo)
    {
        bool createsItem = false;
        bool other = false;
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        {
            uint32 const effect = spellInfo->Effects[i].Effect;
            if (effect == SPELL_EFFECT_CREATE_ITEM || effect == SPELL_EFFECT_CREATE_ITEM_2)
                createsItem = createsItem || spellInfo->Effects[i].ItemType;
            else if (effect)
                other = true;
        }

        uint32 reagentKinds = 0;
        for (uint8 i = 0; i < MAX_SPELL_REAGENTS; ++i)
            if (spellInfo->Reagent[i] > 0 && spellInfo->ReagentCount[i])
                ++reagentKinds;

        uint32 const cooldown = std::max(spellInfo->RecoveryTime, spellInfo->CategoryRecoveryTime);
        return SkillCraftPolicy::IsPlainRecipe((spellInfo->Attributes & SPELL_ATTR0_TRADESPELL) != 0, createsItem, other,
                                               cooldown, reagentKinds);
    }

    std::unordered_map<uint32, RecipeRow> BuildRecipes()
    {
        std::unordered_map<uint32, RecipeRow> rows;
        for (uint32 i = 0; i < sSkillLineAbilityStore.GetNumRows(); ++i)
        {
            SkillLineAbilityEntry const* ability = sSkillLineAbilityStore.LookupEntry(i);
            // The first line of a spell is the one the core raises (Player::UpdateCraftSkill), so only that one counts.
            if (!ability || !ability->skillId || !ability->max_value || rows.count(ability->spellId))
                continue;
            if (!IsRecipeSkill(ability->skillId))
                continue;

            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(ability->spellId);
            if (!spellInfo || !IsPlainCraft(spellInfo))
                continue;

            RecipeRow row;
            row.skill = ability->skillId;
            row.required = ability->req_skill_value;
            row.yellowFrom = ability->min_value;
            row.greyFrom = ability->max_value;
            row.focus = spellInfo->RequiresSpellFocus;
            for (uint8 r = 0; r < MAX_SPELL_REAGENTS; ++r)
                if (spellInfo->Reagent[r] > 0 && spellInfo->ReagentCount[r])
                {
                    row.reagents.push_back({ uint32(spellInfo->Reagent[r]), spellInfo->ReagentCount[r] });
                    row.reagentUnits += spellInfo->ReagentCount[r];
                }
            for (uint8 t = 0; t < 2; ++t)
                if (spellInfo->Totem[t])
                    row.tools.push_back(spellInfo->Totem[t]);
            rows.emplace(ability->spellId, std::move(row));
        }
        return rows;
    }

    std::unordered_map<uint32, RecipeRow> const& Recipes()
    {
        static std::unordered_map<uint32, RecipeRow> const recipes = BuildRecipes();
        return recipes;
    }

    // What the bot can make now, from the recipes it knows: one row per recipe with its skill, reagents and tools measured.
    // The cost is the bot's spell book (a few hundred spells) and a lookup each; callers keep the answer for a while.
    std::vector<SkillCraftPolicy::Candidate> KnownCandidates(Player* bot)
    {
        std::vector<SkillCraftPolicy::Candidate> list;
        auto const& recipes = Recipes();
        for (auto const& entry : bot->GetSpellMap())
        {
            if (entry.second->state == PLAYERSPELL_REMOVED || !entry.second->active || entry.second->disabled)
                continue;

            auto const itr = recipes.find(entry.first);
            if (itr == recipes.end() || !bot->HasSkill(itr->second.skill))
                continue;

            RecipeRow const& row = itr->second;
            SkillCraftPolicy::Candidate c;
            c.spell = entry.first;
            c.skill = row.skill;
            c.skillValue = bot->GetPureSkillValue(row.skill);
            c.skillMax = bot->GetPureMaxSkillValue(row.skill);
            c.required = row.required;
            c.yellowFrom = row.yellowFrom;
            c.greyFrom = row.greyFrom;
            c.focus = row.focus;
            c.reagentUnits = row.reagentUnits;
            // Cheap tests first: a recipe that cannot give a point needs no bag count.
            c.reagentsOwned = c.toolsOwned = true;
            if (!SkillCraftPolicy::GivesSkill(c))
                continue;
            for (Reagent const& reagent : row.reagents)
                if (!bot->HasItemCount(reagent.item, reagent.count))
                {
                    c.reagentsOwned = false;
                    break;
                }
            if (!c.reagentsOwned)
                continue;
            for (uint32 tool : row.tools)
                if (!bot->HasItemCount(tool))
                {
                    c.toolsOwned = false;
                    break;
                }
            if (c.toolsOwned)
                list.push_back(c);
        }
        return list;
    }

    // The stations of the three kinds that stand within reach of the bot, as the core's own spell focus search sees them
    // (half the object's range). Only the kinds a candidate needs are looked up.
    uint32 StationsNear(Player* bot, std::vector<SkillCraftPolicy::Candidate> const& list)
    {
        constexpr float SEARCH_YARDS = 20.0f;
        uint32 mask = 0;
        for (SkillCraftPolicy::Candidate const& c : list)
        {
            uint32 const bit = SkillCraftPolicy::StationBit(c.focus);
            if (!bit || (mask & bit))
                continue;

            GameObject* station = nullptr;
            Skyfire::GameObjectFocusCheck check(bot, c.focus);
            Skyfire::GameObjectSearcher<Skyfire::GameObjectFocusCheck> searcher(bot, station, check);
            bot->VisitNearbyGridObject(SEARCH_YARDS, searcher);
            if (station)
                mask |= bit;
        }
        return mask;
    }

    // One crafting visit of one bot (a town errand): when it began, what it made, and what its skill was at the first cast.
    struct Visit
    {
        bool open = false;
        uint32 startedMs = 0;
        uint32 lastCastMs = 0;
        uint32 casts = 0;
        uint32 failed = 0;
        uint32 skill = 0;
        uint32 skillAtStart = 0;
        uint32 lastSpell = 0;
        bool endedBefore = false;
        uint32 lastEndMs = 0;
        uint32 gapMs = 0;
    };

    struct CachedPlan
    {
        uint32 time = 0;
        bool wanted = false;
        std::vector<uint32> foci;
    };

    struct CachedPick
    {
        uint32 time = 0;
        uint32 spell = 0;
    };

    constexpr uint32 PLAN_CACHE_MS = 60000;
    constexpr uint32 PICK_CACHE_MS = 1500;

    std::mutex sVisitLock;
    std::unordered_map<uint64, Visit> sVisits;
    std::unordered_map<uint64, CachedPlan> sPlans;
    std::unordered_map<uint64, CachedPick> sPicks;

    void FinishVisit(Player* bot, Visit& visit)
    {
        if (!visit.open)
            return;

        uint32 const now = getMSTime();
        visit.open = false;
        visit.endedBefore = true;
        visit.lastEndMs = now;
        // A visit that made nothing waits longer before the next, so a bot that cannot cast here does not keep trying.
        visit.gapMs = visit.casts ? SkillCraftPolicy::VisitGapMs(urand(0, 99)) : SkillCraftPolicy::EMPTY_VISIT_GAP_MS;
        if (visit.casts)
            SF_LOG_INFO("playerbots", "[CRAFT] bot=%s skill=%u value=%u->%u casts=%u failed=%u last=%u seconds=%u",
                        bot->GetName().c_str(), visit.skill, visit.skillAtStart, uint32(bot->GetPureSkillValue(visit.skill)),
                        visit.casts, visit.failed, visit.lastSpell,
                        SkillCraftPolicy::ElapsedMs(visit.startedMs, now) / IN_MILLISECONDS);
    }
}

bool BotCrafting::Enabled()
{
    // Read once on first use, like the other local settings (BotTraining.cpp), to keep PlayerbotAIConfig.h unchanged.
    static bool const enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.AltBotsCraftGear", true);
    return enabled;
}

uint32 BotCrafting::FindCraftableUpgrade(PlayerbotAI* botAI, Player* bot)
{
    uint32 const now = getMSTime();
    {
        std::lock_guard<std::mutex> guard(sLock);
        auto const itr = sCache.find(bot->GetGUID());
        if (itr != sCache.end() && getMSTimeDiff(itr->second.time, now) < RECIPE_CACHE_MS)
            return itr->second.spellId;
    }

    uint32 const spellId = SearchRecipes(botAI, bot);

    std::lock_guard<std::mutex> guard(sLock);
    sCache[bot->GetGUID()] = { now, spellId };
    return spellId;
}

void BotCrafting::Forget(Player* bot)
{
    std::lock_guard<std::mutex> guard(sLock);
    sCache.erase(bot->GetGUID());
}

bool CraftUpgradeAction::Execute(Event /*event*/)
{
    uint32 const spellId = BotCrafting::FindCraftableUpgrade(botAI, bot);
    BotCrafting::Forget(bot);
    if (!spellId || !botAI->CastSpell(spellId, bot))
        return false;

    // The item push equips the result ("equip upgrades packet action"), as with loot.
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    if (ItemTemplate const* proto = spellInfo ? sObjectMgr->GetItemTemplate(CraftedGear(spellInfo)) : nullptr)
    {
        std::ostringstream out;
        out << "I crafted " << proto->Name1 << ".";
        botAI->TellMaster(out.str());
    }
    return true;
}

// BT-776 -------------------------------------------------------------------------------------------------------------

bool BotCrafting::SkillEnabled()
{
    static bool const enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.RandomBotsCraftForSkill", false);
    return enabled;
}

bool BotCrafting::SkillVisitWanted(PlayerbotAI* botAI, Player* bot, std::vector<uint32>& foci)
{
    foci.clear();
    if (!SkillEnabled() || !sRandomPlayerbotMgr->IsRandomBot(bot) || !bot->IsAlive() || bot->InBattleground() ||
        bot->InArena())
        return false;

    uint32 const now = getMSTime();
    {
        std::lock_guard<std::mutex> guard(sVisitLock);
        auto const visit = sVisits.find(bot->GetGUID());
        if (visit != sVisits.end() &&
            (visit->second.open || !SkillCraftPolicy::VisitDue(visit->second.endedBefore, visit->second.lastEndMs,
                                                                visit->second.gapMs, now)))
            return false;

        auto const plan = sPlans.find(bot->GetGUID());
        if (plan != sPlans.end() && SkillCraftPolicy::ElapsedMs(plan->second.time, now) < PLAN_CACHE_MS)
        {
            foci = plan->second.foci;
            return plan->second.wanted;
        }
    }

    BotSkillGrants::EnsureCraftSkills(bot);

    CachedPlan plan;
    plan.time = now;
    if (SkillCraftPolicy::BagsHaveRoom(botAI->GetAiObjectContext()->GetValue<uint8>("bag space")->Get()))
    {
        std::vector<SkillCraftPolicy::Candidate> const list = KnownCandidates(bot);
        plan.foci = SkillCraftPolicy::OrderedFoci(list);
        plan.wanted = !plan.foci.empty();
    }

    std::lock_guard<std::mutex> guard(sVisitLock);
    sPlans[bot->GetGUID()] = plan;
    foci = plan.foci;
    return plan.wanted;
}

void BotCrafting::OnVisitChosen(Player* bot)
{
    // A bot that picks the visit but never gets there (a station it cannot walk to) must not pick it again at once.
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> guard(sVisitLock);
    Visit& visit = sVisits[bot->GetGUID()];
    if (visit.open)
        return;
    visit.endedBefore = true;
    visit.lastEndMs = now;
    visit.gapMs = SkillCraftPolicy::RETRY_GAP_MS;
    sPlans.erase(bot->GetGUID());
}

void BotCrafting::OnVisitStart(Player* bot)
{
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> guard(sVisitLock);
    Visit& visit = sVisits[bot->GetGUID()];
    FinishVisit(bot, visit);
    visit.open = true;
    visit.startedMs = visit.lastCastMs = now;
    visit.casts = visit.failed = 0;
    visit.skill = visit.skillAtStart = visit.lastSpell = 0;
    // The plan that sent the bot here is used up; the next one counts the reagents it has left.
    sPlans.erase(bot->GetGUID());
    sPicks.erase(bot->GetGUID());
}

void BotCrafting::OnVisitEnd(Player* bot)
{
    std::lock_guard<std::mutex> guard(sVisitLock);
    auto const itr = sVisits.find(bot->GetGUID());
    if (itr != sVisits.end())
        FinishVisit(bot, itr->second);
    sPicks.erase(bot->GetGUID());
}

bool BotCrafting::VisitWorking(Player* bot)
{
    uint32 const now = getMSTime();
    std::lock_guard<std::mutex> guard(sVisitLock);
    auto const itr = sVisits.find(bot->GetGUID());
    if (itr == sVisits.end() || !itr->second.open)
        return false;

    // A bot that left its errand without ending the visit closes it here once its time is up.
    Visit& visit = itr->second;
    if (SkillCraftPolicy::ElapsedMs(visit.startedMs, now) >= SkillCraftPolicy::VISIT_MAX_MS + 30000)
    {
        FinishVisit(bot, visit);
        return false;
    }
    return SkillCraftPolicy::VisitWorking(visit.casts, visit.failed, visit.startedMs, visit.lastCastMs, now);
}

uint32 BotCrafting::FindSkillCraft(PlayerbotAI* botAI, Player* bot)
{
    uint32 const now = getMSTime();
    {
        std::lock_guard<std::mutex> guard(sVisitLock);
        auto const itr = sPicks.find(bot->GetGUID());
        if (itr != sPicks.end() && SkillCraftPolicy::ElapsedMs(itr->second.time, now) < PICK_CACHE_MS)
            return itr->second.spell;
    }

    // BT-810: a skill that rose since the last look may have unlocked a recipe the core grants with its value.
    BotSkillGrants::EnsureCraftSkills(bot);

    uint32 spell = 0;
    if (SkillCraftPolicy::BagsHaveRoom(botAI->GetAiObjectContext()->GetValue<uint8>("bag space")->Get()))
    {
        std::vector<SkillCraftPolicy::Candidate> const list = KnownCandidates(bot);
        SkillCraftPolicy::Pick const pick = SkillCraftPolicy::Choose(list, StationsNear(bot, list), false);
        // The core's own last word: the skill, the station, the tools, the reagents and the cooldown.
        if (pick.found && botAI->CanCastSpell(list[pick.index].spell, bot, true))
            spell = list[pick.index].spell;
    }

    std::lock_guard<std::mutex> guard(sVisitLock);
    sPicks[bot->GetGUID()] = { now, spell };
    return spell;
}

void BotCrafting::NoteSkillCast(Player* bot, uint32 spellId, bool started)
{
    uint32 const now = getMSTime();
    uint32 skill = 0;
    if (auto const itr = Recipes().find(spellId); itr != Recipes().end())
        skill = itr->second.skill;

    std::lock_guard<std::mutex> guard(sVisitLock);
    sPicks.erase(bot->GetGUID());
    auto const itr = sVisits.find(bot->GetGUID());
    if (itr == sVisits.end() || !itr->second.open)
        return;

    Visit& visit = itr->second;
    if (!started)
    {
        ++visit.failed;
        return;
    }
    if (!visit.casts && skill)
    {
        visit.skill = skill;
        visit.skillAtStart = bot->GetPureSkillValue(skill);
    }
    ++visit.casts;
    visit.lastCastMs = now;
    visit.lastSpell = spellId;
}

bool CraftForSkillAction::Execute(Event /*event*/)
{
    uint32 const spellId = BotCrafting::FindSkillCraft(botAI, bot);
    if (!spellId)
        return false;

    bool const started = botAI->CastSpell(spellId, bot);
    BotCrafting::NoteSkillCast(bot, spellId, started);
    return started;
}

// BT-811 -------------------------------------------------------------------------------------------------------------

namespace
{
    // One spawn per innkeeper of the open world, built once: a town to walk to for a crafting visit.
    std::vector<ProfessionTrainerPolicy::Spawn> BuildHubs()
    {
        std::vector<ProfessionTrainerPolicy::Spawn> spawns;
        for (auto const& row : sObjectMgr->GetAllCreatureData())
        {
            CreatureData const& data = row.second;
            CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(data.id);
            if (!data.dbData || data.phaseid || data.phaseGroup || !RpgSpawnIndex::OpenWorld(data.mapid) || !creature ||
                !((creature->npcflag | data.npcflag) & UNIT_NPC_FLAG_INNKEEPER))
                continue;

            ProfessionTrainerPolicy::Spawn spawn;
            spawn.entry = data.id;
            spawn.map = data.mapid;
            spawn.x = data.posX;
            spawn.y = data.posY;
            spawn.z = data.posZ;
            spawn.skills = ProfessionTrainerPolicy::HUB_BIT;
            spawn.faction = creature->faction_A;
            spawns.push_back(spawn);
        }
        return spawns;
    }

    std::vector<ProfessionTrainerPolicy::Spawn> const& Hubs()
    {
        static std::vector<ProfessionTrainerPolicy::Spawn> const spawns = BuildHubs();
        return spawns;
    }

    struct HubState
    {
        uint32 lastLookMs = 0;
        bool looked = false;
        uint32 lastTripMs = 0;
        bool tripped = false;
    };

    // A look at the errand targets is a 200 yard scan: at most this often per bot while the wandering status asks.
    constexpr uint32 HUB_LOOK_GAP_MS = 60 * 1000;

    std::mutex sHubLock;
    std::unordered_map<uint64, HubState> sHubStates;
}

bool BotCrafting::HubTripDue(PlayerbotAI* botAI, Player* bot)
{
    if (!SkillEnabled() || !sRandomPlayerbotMgr->IsRandomBot(bot))
        return false;

    uint32 const now = getMSTime();
    {
        std::lock_guard<std::mutex> guard(sHubLock);
        HubState& state = sHubStates[bot->GetGUID()];
        if (state.looked && SkillCraftPolicy::ElapsedMs(state.lastLookMs, now) < HUB_LOOK_GAP_MS)
            return false;
        if (state.tripped && SkillCraftPolicy::ElapsedMs(state.lastTripMs, now) < ProfessionTrainerPolicy::HUB_TRIP_GAP_MS)
            return false;
    }

    std::vector<uint32> foci;
    if (!SkillVisitWanted(botAI, bot, foci))
        return false;

    std::lock_guard<std::mutex> guard(sHubLock);
    HubState& state = sHubStates[bot->GetGUID()];
    state.looked = true;
    state.lastLookMs = now;
    return true;
}

bool BotCrafting::FindFarHub(Player* bot, uint32& mapId, float& x, float& y, float& z, uint32& entry)
{
    FactionTemplateEntry const* botFaction = bot->GetFactionTemplateEntry();
    if (!botFaction)
        return false;

    auto const& hubs = Hubs();
    int const pick = ProfessionTrainerPolicy::NearestSpawnByMask(
        hubs, bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), ProfessionTrainerPolicy::HUB_BIT,
        ProfessionTrainerPolicy::HUB_YARDS, [&](ProfessionTrainerPolicy::Spawn const& spawn) {
            FactionTemplateEntry const* faction = sFactionTemplateStore.LookupEntry(spawn.faction);
            return faction && faction->IsFriendlyTo(*botFaction);
        });
    if (pick < 0)
        return false;

    ProfessionTrainerPolicy::Spawn const& spawn = hubs[size_t(pick)];
    mapId = spawn.map;
    x = spawn.x;
    y = spawn.y;
    z = spawn.z;
    entry = spawn.entry;
    return true;
}

void BotCrafting::NoteHubTrip(Player* bot)
{
    std::lock_guard<std::mutex> guard(sHubLock);
    HubState& state = sHubStates[bot->GetGUID()];
    state.tripped = true;
    state.lastTripMs = getMSTime();
}
