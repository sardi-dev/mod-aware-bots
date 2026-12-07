/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "BotSkill.h"

#include "ArenaLadder.h"
#include "Config.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "OwnerGroupRolePolicy.h"
#include "SkillMistakePolicy.h"
#include "SkillTierPolicy.h"
#include "InterruptGate.h"
#include "Spell.h"
#include "Timer.h"

#include <algorithm>

namespace
{
    struct Settings
    {
        bool enabled;
        bool ownerGroupRoles;
        bool mistakes;
        BotSkillMath::Shares shares;
        uint32 minMs[3];
        uint32 maxMs[3];
    };

    uint32 Value(char const* key, int32 fallback)
    {
        return uint32(std::max(0, sConfigMgr->GetIntDefault(key, fallback)));
    }

    // Read once on first use, like the other local settings (MarkTriggers.cpp).
    Settings const& Cfg()
    {
        static Settings const settings = []
        {
            Settings s;
            s.enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.SkillTiers.Enable", true);
            s.ownerGroupRoles = sConfigMgr->GetBoolDefault("AiPlayerbot.SkillTiers.OwnerGroupRoles.Enable", true);
            s.mistakes = sConfigMgr->GetBoolDefault("AiPlayerbot.SkillTiers.Mistakes.Enable", false);
            s.shares.expertPercent = std::min(100u, Value("AiPlayerbot.SkillTiers.ExpertPercent", int32(BotSkillMath::DEFAULT_EXPERT_PERCENT)));
            s.shares.goodPercent = std::min(100u - s.shares.expertPercent, Value("AiPlayerbot.SkillTiers.GoodPercent", int32(BotSkillMath::DEFAULT_GOOD_PERCENT)));
            s.minMs[0] = Value("AiPlayerbot.SkillTiers.ExpertDelayMinMs", 0);
            s.maxMs[0] = std::max(s.minMs[0], Value("AiPlayerbot.SkillTiers.ExpertDelayMaxMs", 0));
            s.minMs[1] = Value("AiPlayerbot.SkillTiers.GoodDelayMinMs", 150);
            s.maxMs[1] = std::max(s.minMs[1], Value("AiPlayerbot.SkillTiers.GoodDelayMaxMs", 400));
            s.minMs[2] = Value("AiPlayerbot.SkillTiers.CasualDelayMinMs", 400);
            s.maxMs[2] = std::max(s.minMs[2], Value("AiPlayerbot.SkillTiers.CasualDelayMaxMs", 900));
            return s;
        }();
        return settings;
    }

    // BT-153 (owner, 2026-11-12): battlegrounds play the tier mix too (then 10 / 60 / 30, now 20 / 60 / 20), because the
    // battleground playbooks mark their rules core, good or expert. Arenas stay as they were: the arena work decides later.
    // InArena() is the test, not InBattleground(): an arena match is a battleground to the core.
    bool Tiered(Player* bot)
    {
        return Cfg().enabled && bot && !bot->InArena();
    }

    // The tier from the guid alone, the one a bot starts at.
    BotSkillMath::Tier SeededTier(uint32 guidLow)
    {
        return BotSkillMath::TierOf(guidLow, Cfg().shares);
    }

    // The tier a random bot plays at outside a ladder match, false for a bot that has none (an alt bot, tiers off, an arena
    // bot). The first ask of a session reads the bot's saved promoted tier (ADR 0037: promotion only, never lower)
    // and keeps the answer on the bot's PlayerbotAI; every later ask is one hash lookup and one atomic read. Only a tier is
    // kept: a bot that is not (yet) in the random bot list is asked again, as before.
    bool Resolve(Player* bot, BotSkillMath::Tier& tier)
    {
        if (!Tiered(bot))
            return false;

        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (!botAI)
        {
            // No AI object (a bot between logins): the seeded tier, as it always was, and nothing is kept.
            if (!sRandomPlayerbotMgr->IsRandomBot(bot))
                return false;

            tier = SeededTier(bot->GetGUIDLow());
            return true;
        }

        SkillTierPolicy::Cache& cache = botAI->SkillTierCache();
        uint32 code = cache.code.load(std::memory_order_relaxed);
        if (code == SkillTierPolicy::CODE_NONE)
        {
            if (!sRandomPlayerbotMgr->IsRandomBot(bot))
                return false;

            code = SkillTierPolicy::CodeOf(SkillTierPolicy::Effective(SeededTier(bot->GetGUIDLow()),
                sRandomPlayerbotMgr->GetValue(bot, SkillTierPolicy::KEY_TIER)));
            cache.code.store(code, std::memory_order_relaxed);
        }

        return SkillTierPolicy::TierFromCode(code, tier);
    }

    // BT-154 (owner, 2026-11-12): inside a ladder arena match a bot plays at its team's tier, the weakest member's.
    // Battlegrounds and unranked arena play keep the rules above.
    bool ArenaTier(Player* bot, BotSkillMath::Tier& tier)
    {
        return Cfg().enabled && bot && bot->InArena() && ArenaLadder::TeamTierOf(bot->GetGUIDLow(), tier);
    }
}  // namespace

namespace BotSkill
{
    BotSkillMath::Tier TierOf(Player* bot)
    {
        BotSkillMath::Tier tier;
        if (ArenaTier(bot, tier))
            return tier;

        return Resolve(bot, tier) ? tier : BotSkillMath::Tier::EXPERT;
    }

    bool MayFillGroupRole(Player* bot, bool tankOrHealer)
    {
        return OwnerGroupRolePolicy::MayFill(Cfg().ownerGroupRoles, tankOrHealer, TierOf(bot));
    }

    bool OwnerGroupRolesEnabled()
    {
        return Cfg().enabled && Cfg().ownerGroupRoles;
    }

    bool TurnsDownInvite(Player* bot, bool inviterInDungeon, bool tankOrHealer)
    {
        return OwnerGroupRolePolicy::TurnsDownInvite(Cfg().ownerGroupRoles, inviterInDungeon, tankOrHealer, TierOf(bot));
    }

    bool MayBeRecruited(Player* bot, bool playerServed, bool tankOrHealer)
    {
        return OwnerGroupRolePolicy::MayRecruit(Cfg().ownerGroupRoles, playerServed, tankOrHealer, TierOf(bot));
    }

    bool StepsAsideForPlayer(Player* bot, bool isLeader, bool tankOrHealer)
    {
        return OwnerGroupRolePolicy::StepsAside(Cfg().ownerGroupRoles, true, isLeader, tankOrHealer, TierOf(bot));
    }

    bool HasTier(Player* bot)
    {
        BotSkillMath::Tier tier;
        return Resolve(bot, tier);
    }

    uint32 ExpertSharePercent()
    {
        return Cfg().shares.expertPercent;
    }

    BotSkillMath::Tier SeededTierOf(uint32 guidLow)
    {
        return SeededTier(guidLow);
    }

    bool Promote(Player* bot, BotSkillMath::Tier to)
    {
        BotSkillMath::Tier current;
        if (!Resolve(bot, current) || !SkillTierPolicy::IsPromotion(current, to))
            return false;

        // Saved first: the cache of this session follows the row, so a bot never plays at a tier it does not keep.
        sRandomPlayerbotMgr->SetValueFor(bot, SkillTierPolicy::KEY_TIER, SkillTierPolicy::CodeOf(to),
            SkillTierPolicy::STORED_LIFETIME_SECONDS);
        if (PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot))
            botAI->SkillTierCache().code.store(SkillTierPolicy::CodeOf(to), std::memory_order_relaxed);
        return true;
    }

    bool Uses(Player* bot, BotSkillMath::Tier line)
    {
        return BotSkillMath::Uses(TierOf(bot), line);
    }

    uint32 ExtraReactionMs(Player* bot)
    {
        BotSkillMath::Tier tier;
        if (!ArenaTier(bot, tier) && !Resolve(bot, tier))
            return 0;

        uint32 const low = Cfg().minMs[uint32(tier)];
        uint32 const high = Cfg().maxMs[uint32(tier)];
        return high > low ? urand(low, high) : low;
    }
}

bool BotSkill::MissesInterrupt(Player* bot, Unit* caster)
{
    if (!Cfg().enabled || !Cfg().mistakes || !bot || !caster || !HasTier(bot))
        return false;
    // Only the generic interrupt of a PvE group: solo bots, battlegrounds, arenas and player casters keep their paths.
    if (!MopDungeon::GroupPveInterrupt(bot, caster))
        return false;
    BotSkillMath::Tier const tier = TierOf(bot);
    if (tier == BotSkillMath::Tier::EXPERT)
        return false;
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI)
        return false;
    Spell const* cast = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!cast)
        cast = caster->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (!cast || !cast->GetSpellInfo())
        return false;
    uint64 const occurrence = botAI->InterruptOccurrences().Observe(caster->GetGUID(), cast->GetSpellInfo()->Id,
                                                                    getMSTime(), uint64(reinterpret_cast<uintptr_t>(cast)));
    if (!occurrence)
        return false;
    // The occurrence numbers start again at every login; the salt keeps a bot from repeating the same misses each session.
    static uint32 const sessionSalt = getMSTime();
    bool const miss = SkillMistakePolicy::Miss(true, tier, SkillMistakePolicy::Kind::INTERRUPT,
                                               SkillMistakePolicy::EpisodeKey{bot->GetGUIDLow() ^ sessionSalt, occurrence});
    if (miss)
        SF_LOG_DEBUG("playerbots", "[TIER] %s lets %s's cast of %u go by (occurrence %llu)", bot->GetName().c_str(),
                     caster->GetName().c_str(), cast->GetSpellInfo()->Id, (unsigned long long)occurrence);
    return miss;
}
