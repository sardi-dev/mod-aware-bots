/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE). See BotSkillPromotion.h.
 */

#include "BotSkillPromotion.h"

#include "BotSkill.h"
#include "Config.h"
#include "DBCEnums.h"
#include "DBCStores.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "RandomPlayerbotMgr.h"
#include "SkillTierPolicy.h"
#include "Timer.h"

#include <algorithm>
#include <ctime>
#include <deque>
#include <string>
#include <unordered_set>
#include <vector>

// SkillTierPolicy.h names the criteria types by number so that the tests need no game header; they must stay the core's.
static_assert(ACHIEVEMENT_CRITERIA_TYPE_KILL_CREATURE == SkillTierPolicy::CRITERIA_KILL_CREATURE, "criteria type moved");
static_assert(ACHIEVEMENT_CRITERIA_TYPE_WIN_BG == SkillTierPolicy::CRITERIA_WIN_BG, "criteria type moved");
static_assert(ACHIEVEMENT_CRITERIA_TYPE_WIN_ARENA == SkillTierPolicy::CRITERIA_WIN_ARENA, "criteria type moved");
static_assert(ACHIEVEMENT_CRITERIA_TYPE_WIN_RATED_ARENA == SkillTierPolicy::CRITERIA_WIN_RATED_ARENA, "criteria type moved");
static_assert(ACHIEVEMENT_CRITERIA_TYPE_WIN_DUEL == SkillTierPolicy::CRITERIA_WIN_DUEL, "criteria type moved");
static_assert(ACHIEVEMENT_CRITERIA_TYPE_LOSE_DUEL == SkillTierPolicy::CRITERIA_LOSE_DUEL, "criteria type moved");
static_assert(CREATURE_ELITE_WORLDBOSS == 3, "creature rank moved");
static_assert(CREATURE_FLAG_EXTRA_INSTANCE_BIND == 0x1, "creature flag moved");
static_assert(CREATURE_TYPEFLAGS_BOSS == 0x4, "creature type flag moved");

namespace
{
    struct Settings
    {
        bool enable;
        uint32 intervalSeconds;
        SkillTierPolicy::PromotionConfig rules;
    };

    uint32 Value(char const* key, int32 fallback, int32 maximum = 1000000)
    {
        return uint32(std::min(maximum, std::max(0, sConfigMgr->GetIntDefault(key, fallback))));
    }

    // Read once on first use, like the other local settings (BotSkill.cpp).
    Settings const& Cfg()
    {
        static Settings const settings = []
        {
            Settings s;
            SkillTierPolicy::PromotionConfig const defaults;
            s.enable = sConfigMgr->GetBoolDefault("AiPlayerbot.SkillTiers.Promotion.Enable", false);
            s.intervalSeconds = std::max(1u, Value("AiPlayerbot.SkillTiers.Promotion.IntervalHours", 7 * 24, 24 * 3650)) * 3600u;
            s.rules.clearPoints = Value("AiPlayerbot.SkillTiers.Promotion.DungeonClearPoints", int32(defaults.clearPoints));
            s.rules.bossPoints = Value("AiPlayerbot.SkillTiers.Promotion.BossKillPoints", int32(defaults.bossPoints));
            s.rules.duelPoints = Value("AiPlayerbot.SkillTiers.Promotion.DuelWinPoints", int32(defaults.duelPoints));
            s.rules.bgPoints = Value("AiPlayerbot.SkillTiers.Promotion.BattlegroundWinPoints", int32(defaults.bgPoints));
            s.rules.arenaPoints = Value("AiPlayerbot.SkillTiers.Promotion.ArenaWinPoints", int32(defaults.arenaPoints));
            s.rules.goodScore = Value("AiPlayerbot.SkillTiers.Promotion.CasualToGoodScore", int32(defaults.goodScore));
            s.rules.expertScore = Value("AiPlayerbot.SkillTiers.Promotion.GoodToExpertScore", int32(defaults.expertScore));
            s.rules.sourceCapPercent = Value("AiPlayerbot.SkillTiers.Promotion.SourceCapPercent", int32(defaults.sourceCapPercent), 100);
            s.rules.minDuels = Value("AiPlayerbot.SkillTiers.Promotion.DuelMinDuels", int32(defaults.minDuels));
            s.rules.goodDuelWinPercent = Value("AiPlayerbot.SkillTiers.Promotion.GoodDuelWinPercent", int32(defaults.goodDuelWinPercent), 100);
            s.rules.expertDuelWinPercent = Value("AiPlayerbot.SkillTiers.Promotion.ExpertDuelWinPercent", int32(defaults.expertDuelWinPercent), 100);
            s.rules.neverGrowPercent = Value("AiPlayerbot.SkillTiers.Promotion.NeverGrowPercent", int32(defaults.neverGrowPercent), 100);
            s.rules.expertMarginPercent = Value("AiPlayerbot.SkillTiers.Promotion.ExpertMarginPercent", int32(defaults.expertMarginPercent), 100);
            return s;
        }();
        return settings;
    }

    // The pass looks for due bots this often; a bot's check is once a week, so this only sets how fast a bot that just came
    // online is noticed.
    constexpr uint32 SCAN_GAP_SECONDS = 600;
    constexpr uint32 FIRST_SCAN_SECONDS = 60;
    // Reads asked per run (one run every RUN_GAP_MS) and kept in flight at once: a start with hundreds of due bots is spread
    // over minutes, not asked in one tick.
    constexpr uint32 RUN_GAP_MS = 5000;
    constexpr size_t ASK_PER_RUN = 3;
    constexpr size_t MAX_IN_FLIGHT = 6;
    // A read that has not answered by now is reported once; it keeps counting as in flight (cancelling a future does not cancel the
    // database work, so more reads on top of it would only pile up) until it answers or, at the hard limit, is given up on.
    constexpr uint32 ANSWER_WAIT_SECONDS = 120;
    constexpr uint32 ANSWER_GIVE_UP_SECONDS = 1800;
    // The summary stamp sits in the bot table under bot 0 (like the bot count of the manager).
    constexpr char const* KEY_SUMMARY = "skill_summary";

    struct Pending
    {
        uint32 guid = 0;
        uint32 askedAt = 0;
        bool lateReported = false;
        QueryResultFuture rows;
    };

    // World thread only.
    std::deque<uint32> queue;
    std::unordered_set<uint32> queued;
    std::vector<Pending> inFlight;
    uint32 lastRunMs = 0;
    uint32 nextScanAt = 0;

    struct Counters
    {
        uint32 checked = 0;
        uint32 seeded = 0;
        uint32 stays = 0;
        uint32 promotedGood = 0;
        uint32 promotedExpert = 0;
        uint32 neverGrows = 0;
        uint32 expertsFull = 0;
    } counters;

    uint32 Now()
    {
        return uint32(time(nullptr));
    }

    char const* TierName(BotSkillMath::Tier tier)
    {
        switch (tier)
        {
            case BotSkillMath::Tier::EXPERT: return "expert";
            case BotSkillMath::Tier::GOOD: return "good";
            default: return "casual";
        }
    }

    // The online random bots with a tier, and how many of them are experts.
    void Census(uint32& experts, uint32& good, uint32& casual)
    {
        experts = good = casual = 0;
        for (Player* bot : sRandomPlayerbotMgr->GetPlayerBotsSnapshot())
        {
            if (!bot || !BotSkill::HasTier(bot))
                continue;

            switch (BotSkill::TierOf(bot))
            {
                case BotSkillMath::Tier::EXPERT: ++experts; break;
                case BotSkillMath::Tier::GOOD: ++good; break;
                default: ++casual; break;
            }
        }
    }

    bool Due(Player* bot, uint32 now)
    {
        uint32 const last = sRandomPlayerbotMgr->GetValue(bot, SkillTierPolicy::KEY_CHECK);
        bool const haveSnapshot = !sRandomPlayerbotMgr->GetData(bot->GetGUIDLow(), SkillTierPolicy::KEY_CHECK).empty();
        return SkillTierPolicy::NextStep(now, last, haveSnapshot, Cfg().intervalSeconds) != SkillTierPolicy::Step::Wait;
    }

    // Online random bots whose check is due join the queue (once each).
    void Scan(uint32 now)
    {
        for (Player* bot : sRandomPlayerbotMgr->GetPlayerBotsSnapshot())
        {
            if (!bot || !bot->IsInWorld() || !BotSkill::HasTier(bot) || queued.count(bot->GetGUIDLow()))
                continue;

            if (Due(bot, now))
            {
                queue.push_back(bot->GetGUIDLow());
                queued.insert(bot->GetGUIDLow());
            }
        }
    }

    void Ask(uint32 now)
    {
        for (size_t asked = 0; asked < ASK_PER_RUN && !queue.empty() && inFlight.size() < MAX_IN_FLIGHT; ++asked)
        {
            Pending pending;
            pending.guid = queue.front();
            pending.askedAt = now;
            queue.pop_front();
            pending.rows = CharacterDatabase.AsyncPQuery(
                "SELECT `criteria`, `counter` FROM `character_achievement_progress` WHERE `guid` = %u", pending.guid);
            inFlight.push_back(pending);
        }
    }

    // What the core counted for the bot, from the rows of its criteria progress, and the dungeon runs the module counted. The rows
    // are what the core last saved (at the bot's login they are what it holds in memory, and its periodic save is minutes behind a
    // bot that has been online), so the snapshot and the later reading lag alike and the error is a one-off of a few minutes of
    // play.
    SkillTierPolicy::Stats Gather(QueryResult const& rows, Player* bot)
    {
        SkillTierPolicy::Gatherer gatherer;
        if (rows)
        {
            do
            {
                Field* fields = rows->Fetch();
                CriteriaEntry const* criteria = sCriteriaStore.LookupEntry(fields[0].GetUInt32());
                if (!criteria)
                    continue;

                uint32 const asset = criteria->raw.criteriaArg1;
                bool boss = false;
                if (criteria->type == ACHIEVEMENT_CRITERIA_TYPE_KILL_CREATURE)
                {
                    CreatureTemplate const* creature = sObjectMgr->GetCreatureTemplate(asset);
                    boss = creature && SkillTierPolicy::IsBossCreature(creature->rank, creature->flags_extra, creature->type_flags);
                }

                gatherer.Add(SkillTierPolicy::SourceOf(criteria->type, boss), asset, fields[1].GetUInt64());
            } while (rows->NextRow());
        }

        SkillTierPolicy::Stats stats = gatherer.Result();
        stats.clears = sRandomPlayerbotMgr->GetValue(bot, SkillTierPolicy::KEY_CLEARS);
        return stats;
    }

    void Save(Player* bot, uint32 now, SkillTierPolicy::Stats const& snapshot)
    {
        sRandomPlayerbotMgr->SetValueFor(bot, SkillTierPolicy::KEY_CHECK, now, SkillTierPolicy::STORED_LIFETIME_SECONDS,
            SkillTierPolicy::Encode(snapshot));
    }

    // One bot's check, with the numbers the core counted for it.
    void Check(Player* bot, SkillTierPolicy::Stats const& now, uint32 nowSeconds)
    {
        Settings const& settings = Cfg();
        SkillTierPolicy::Stats snapshot;
        uint32 const last = sRandomPlayerbotMgr->GetValue(bot, SkillTierPolicy::KEY_CHECK);
        bool const haveSnapshot = SkillTierPolicy::Decode(sRandomPlayerbotMgr->GetData(bot->GetGUIDLow(), SkillTierPolicy::KEY_CHECK), snapshot);
        switch (SkillTierPolicy::NextStep(nowSeconds, last, haveSnapshot, settings.intervalSeconds))
        {
            case SkillTierPolicy::Step::Wait:
                return;
            case SkillTierPolicy::Step::Seed:
                // The numbers of today are the starting line; the bot has nothing to show for them.
                Save(bot, nowSeconds, now);
                ++counters.seeded;
                return;
            case SkillTierPolicy::Step::Evaluate:
                break;
        }

        ++counters.checked;
        BotSkillMath::Tier const current = BotSkill::TierOf(bot);
        bool room = true;
        if (current == BotSkillMath::Tier::GOOD)
        {
            uint32 experts, good, casual;
            Census(experts, good, casual);
            room = SkillTierPolicy::ExpertRoom(experts, experts + good + casual, BotSkill::ExpertSharePercent(),
                settings.rules.expertMarginPercent);
        }

        SkillTierPolicy::Stats const delta = SkillTierPolicy::Since(now, snapshot);
        SkillTierPolicy::Decision const decision = SkillTierPolicy::Decide(current, delta, settings.rules,
            SkillTierPolicy::NeverGrows(bot->GetGUIDLow(), settings.rules.neverGrowPercent), room);
        switch (decision.outcome)
        {
            case SkillTierPolicy::Outcome::Promoted:
                if (!BotSkill::Promote(bot, decision.tier))
                    return;

                // The bot mentions it to the next human group it joins (BotTierLines), and its next promotion needs new experience.
                sRandomPlayerbotMgr->SetValueFor(bot, SkillTierPolicy::KEY_PROMO, SkillTierPolicy::CodeOf(decision.tier),
                    SkillTierPolicy::STORED_LIFETIME_SECONDS);
                Save(bot, nowSeconds, now);
                ++(decision.tier == BotSkillMath::Tier::GOOD ? counters.promotedGood : counters.promotedExpert);
                SF_LOG_INFO("playerbots", "[TIER] %s promoted from %s to %s: score %u of %u (clears %u, bosses %u, duels %u, "
                    "battlegrounds %u, arenas %u) from %u clears, %u boss kills, %u duels won and %u lost, %u battlegrounds, "
                    "%u arena matches won since its last check or promotion",
                    bot->GetName().c_str(), TierName(current), TierName(decision.tier), decision.score.total,
                    decision.score.needed, decision.score.clears, decision.score.bosses, decision.score.duels,
                    decision.score.bgs, decision.score.arenas, delta.clears, delta.bossKills, delta.duelWins,
                    delta.duelLosses, delta.bgWins, delta.arenaWins);
                return;
            case SkillTierPolicy::Outcome::NeverGrows:
                ++counters.neverGrows;
                break;
            case SkillTierPolicy::Outcome::ExpertsFull:
                ++counters.expertsFull;
                break;
            default:
                ++counters.stays;
                break;
        }

        // Nothing changed: only the time moves, the snapshot stays where the experience is counted from.
        Save(bot, nowSeconds, snapshot);
    }

    // The answers that came back. A read that is late stays in flight (and its bot stays queued, so it is not asked for twice); one
    // that never answers is given up on after ANSWER_GIVE_UP_SECONDS and the next scan asks again.
    void TakeAnswers(uint32 now)
    {
        for (auto itr = inFlight.begin(); itr != inFlight.end();)
        {
            bool const answered = itr->rows.ready();
            if (!answered)
            {
                if (now < itr->askedAt + ANSWER_GIVE_UP_SECONDS)
                {
                    if (!itr->lateReported && now >= itr->askedAt + ANSWER_WAIT_SECONDS)
                    {
                        itr->lateReported = true;
                        SF_LOG_WARN("playerbots", "[TIER] the criteria read of bot %u has not answered in %u s, still waiting",
                                    itr->guid, ANSWER_WAIT_SECONDS);
                    }

                    ++itr;
                    continue;
                }

                SF_LOG_WARN("playerbots", "[TIER] the criteria read of bot %u never answered, given up", itr->guid);
            }
            else
            {
                QueryResult rows;
                itr->rows.get(rows);
                Player* bot = sRandomPlayerbotMgr->GetPlayerBot(itr->guid);
                if (bot && bot->IsInWorld() && BotSkill::HasTier(bot))
                    Check(bot, Gather(rows, bot), now);
            }

            queued.erase(itr->guid);
            itr = inFlight.erase(itr);
        }
    }

    void Summary(uint32 now)
    {
        uint32 const none = 0;
        uint32 const stamp = sRandomPlayerbotMgr->GetValue(none, KEY_SUMMARY);
        if (!stamp)
        {
            sRandomPlayerbotMgr->SetValueFor(none, KEY_SUMMARY, now, SkillTierPolicy::STORED_LIFETIME_SECONDS);
            return;
        }

        if (now < stamp || now - stamp < Cfg().intervalSeconds)
            return;

        uint32 experts, good, casual;
        Census(experts, good, casual);
        SF_LOG_INFO("playerbots", "[TIER] weekly: online bots %u expert, %u good, %u casual; checked %u, first check %u; "
            "promoted %u to good and %u to expert; stayed %u, held (never grows) %u, held (experts full) %u",
            experts, good, casual, counters.checked, counters.seeded, counters.promotedGood, counters.promotedExpert,
            counters.stays, counters.neverGrows, counters.expertsFull);
        counters = Counters();
        sRandomPlayerbotMgr->SetValueFor(none, KEY_SUMMARY, now, SkillTierPolicy::STORED_LIFETIME_SECONDS);
    }
}

namespace BotSkillPromotion
{
    bool Enabled() { return Cfg().enable; }

    void Update()
    {
        if (!Cfg().enable)
            return;

        uint32 const nowMs = getMSTime();
        if (lastRunMs && getMSTimeDiff(lastRunMs, nowMs) < RUN_GAP_MS)
            return;

        lastRunMs = nowMs;
        uint32 const now = Now();
        TakeAnswers(now);

        if (!nextScanAt)
            nextScanAt = now + FIRST_SCAN_SECONDS;
        else if (now >= nextScanAt)
        {
            nextScanAt = now + SCAN_GAP_SECONDS;
            Scan(now);
        }

        Ask(now);
        Summary(now);
    }

    void OnRunFinished(Player* bot)
    {
        if (!Cfg().enable || !bot || !BotSkill::HasTier(bot))
            return;

        sRandomPlayerbotMgr->SetValueFor(bot, SkillTierPolicy::KEY_CLEARS,
            sRandomPlayerbotMgr->GetValue(bot, SkillTierPolicy::KEY_CLEARS) + 1, SkillTierPolicy::STORED_LIFETIME_SECONDS);
    }
}
