/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "BotSkillGrants.h"

#include "DBCStores.h"
#include "DBCEnums.h"
#include "Log.h"
#include "Player.h"
#include "RandomPlayerbotMgr.h"
#include "SkillGrantPolicy.h"

#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace
{
    // The values at which a skill grants spells with its value, from the client data, built once on first use.
    std::unordered_map<uint32, std::vector<uint32>> BuildThresholds()
    {
        std::unordered_map<uint32, std::vector<uint32>> thresholds;
        for (uint32 i = 0; i < sSkillLineAbilityStore.GetNumRows(); ++i)
            if (SkillLineAbilityEntry const* ability = sSkillLineAbilityStore.LookupEntry(i))
                if (ability->learnOnGetSkill == ABILITY_LEARNED_ON_GET_PROFESSION_SKILL)
                    thresholds[ability->skillId].push_back(ability->req_skill_value);
        for (auto& entry : thresholds)
        {
            std::sort(entry.second.begin(), entry.second.end());
            entry.second.erase(std::unique(entry.second.begin(), entry.second.end()), entry.second.end());
        }
        return thresholds;
    }

    std::vector<uint32> const& ThresholdsOf(uint32 skill)
    {
        static std::unordered_map<uint32, std::vector<uint32>> const all = BuildThresholds();
        static std::vector<uint32> const none;
        auto const itr = all.find(skill);
        return itr != all.end() ? itr->second : none;
    }

    struct Asked
    {
        size_t reached = 0;
    };

    std::mutex sLock;
    std::unordered_map<uint64, Asked> sAsked;  // bot and skill
}

void BotSkillGrants::Ensure(Player* bot, uint32 skill)
{
    if (!bot || !bot->HasSkill(skill) || !sRandomPlayerbotMgr->IsRandomBot(bot))
        return;

    uint32 const value = bot->GetPureSkillValue(skill);
    size_t const reachedNow = SkillGrantPolicy::Reached(ThresholdsOf(skill), value);
    uint64 const key = (uint64(bot->GetGUIDLow()) << 16) | skill;
    {
        std::lock_guard<std::mutex> guard(sLock);
        auto const itr = sAsked.find(key);
        if (!SkillGrantPolicy::NeedsAsk(itr != sAsked.end(), itr != sAsked.end() ? itr->second.reached : 0, reachedNow))
            return;
        sAsked[key].reached = reachedNow;
    }

    size_t const before = bot->GetSpellMap().size();
    bot->learnSkillRewardedSpells(skill, value);
    size_t const after = bot->GetSpellMap().size();
    // One line per ask that taught something: the live count of bots that were missing a granted spell.
    if (after > before)
        SF_LOG_INFO("playerbots", "[SKILLSPELLS] %s skill=%u value=%u learned=%u", bot->GetName().c_str(), skill, value,
                    uint32(after - before));
}

void BotSkillGrants::EnsureCraftSkills(Player* bot)
{
    static uint32 const skills[] = { 129, 164, 165, 171, 185, 186, 197, 202, 333, 755, 773 };
    for (uint32 skill : skills)
        Ensure(bot, skill);
}
