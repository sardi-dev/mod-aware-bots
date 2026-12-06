/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE). See BotTierLines.h.
 */

#include "BotTierLines.h"

#include "BotSkill.h"
#include "BotVoice.h"
#include "Config.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"
#include "SkillTierPolicy.h"
#include "TierLinesPolicy.h"
#include "Timer.h"
#include "WorldSession.h"

#include <mutex>
#include <unordered_map>
#include <vector>

namespace
{
    using TierLinesPolicy::Kind;
    using BotSkillMath::Tier;

    // The bookkeeping map is trimmed past this size.
    size_t const TRIM_SIZE = 512;

    std::mutex hintLock;
    std::unordered_map<uint64, uint32> lastHint;  // (bot guid << 32 | human guid) -> when the bot last said a duel hint to them

    bool IsHuman(Player* player)
    {
        return player && player->GetSession() && !player->GetSession()->IsBot();
    }

    // A module bot of the random bots that can talk and has a tier.
    PlayerbotAI* TieredBotAI(Player* bot)
    {
        if (!bot || !bot->IsInWorld() || !bot->GetSession() || !bot->GetSession()->IsBot())
            return nullptr;

        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        return botAI && !botAI->IsRealPlayer() && BotSkill::HasTier(bot) ? botAI : nullptr;
    }

    bool InMatch(Player* bot)
    {
        return bot->InBattleground() || bot->InArena();
    }

    // A player is in the bot's group: the promotion is for a human to hear, so the note is neither chosen nor cleared before.
    bool GroupHasHuman(Player* bot)
    {
        Group* group = bot->GetGroup();
        if (!group)
            return false;

        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (IsHuman(ref->GetSource()))
                return true;
        return false;
    }

    std::vector<std::string> PoolOf(Kind kind, Tier tier)
    {
        TierLinesText::Pool const pool = TierLinesPolicy::FallbackPool(kind, tier);
        std::vector<std::string> lines;
        for (size_t i = 0; i < pool.count; ++i)
            lines.push_back(pool.lines[i]);
        return lines;
    }

    uint64 PairKey(Player* bot, Player* human)
    {
        return (uint64(bot->GetGUIDLow()) << 32) | human->GetGUIDLow();
    }

    // One duel hint: the pair is quiet for a minute after a hint, then the kind's chance rolls, then the voice speaks (its own
    // gap for the bot applies). Always true to the caller: the duel chat is the tier lines' own.
    void DuelHint(PlayerbotAI* botAI, Player* bot, Player* human, Kind kind)
    {
        Tier const tier = BotSkill::TierOf(bot);
        if (!TierLinesPolicy::ChancePercent(kind, tier) || InMatch(bot))
            return;

        uint32 const now = getMSTime();
        uint64 const key = PairKey(bot, human);
        {
            std::lock_guard<std::mutex> guard(hintLock);
            auto const last = lastHint.find(key);
            if (!TierLinesPolicy::CooldownOver(last != lastHint.end(), last != lastHint.end() ? last->second : 0, now,
                                               TierLinesPolicy::DUEL_HINT_COOLDOWN_MS))
                return;
        }

        if (!TierLinesPolicy::Speaks(kind, tier, urand(1, 100)))
            return;

        if (!BotVoice::SayOpen(botAI, TierLinesPolicy::KeyOf(kind, tier), PoolOf(kind, tier)))
            return;

        std::lock_guard<std::mutex> guard(hintLock);
        lastHint[key] = now;
        if (lastHint.size() >= TRIM_SIZE)
            for (auto itr = lastHint.begin(); itr != lastHint.end();)
                itr = getMSTimeDiff(itr->second, now) > TierLinesPolicy::DUEL_HINT_COOLDOWN_MS ? lastHint.erase(itr) : std::next(itr);
    }

    // The tier the bot was promoted to and has not told a group yet; false when there is none (or the note is stale).
    bool PendingPromotion(Player* bot, Tier& promotedTo)
    {
        Tier noted;
        if (!SkillTierPolicy::TierFromCode(sRandomPlayerbotMgr->GetValue(bot, SkillTierPolicy::KEY_PROMO), noted) ||
            noted == Tier::CASUAL)
            return false;

        // A note that is no longer the bot's tier is stale (a later promotion replaces it, so this is only a damaged value).
        promotedTo = noted;
        return BotSkill::TierOf(bot) == noted;
    }
}

namespace BotTierLines
{
    bool Enabled()
    {
        static bool const enabled = sConfigMgr->GetBoolDefault("AiPlayerbot.SkillTiers.Lines.Enable", false);
        return enabled;
    }

    bool PromotionPending(Player* bot)
    {
        Tier promotedTo;
        return Enabled() && BotVoice::Enabled() && TieredBotAI(bot) && !InMatch(bot) && GroupHasHuman(bot) &&
               PendingPromotion(bot, promotedTo);
    }

    namespace
    {
        // Bots whose promotion line has to be tried again (the invite path has no plan that retries, as the finder manners do).
        constexpr uint32 RETRY_GAP_MS = 3000;
        constexpr uint32 RETRY_FOR_MS = 10 * 60 * 1000;
        std::mutex retryLock;
        std::unordered_map<uint32, uint32> retrySince;  // bot guid -> when the first try failed
        uint32 lastRetryMs = 0;
    }

    void RetryGreeting(PlayerbotAI* botAI)
    {
        if (!botAI || !botAI->GetBot())
            return;

        std::lock_guard<std::mutex> guard(retryLock);
        retrySince.emplace(botAI->GetBot()->GetGUIDLow(), getMSTime());
    }

    void Update()
    {
        {
            std::lock_guard<std::mutex> guard(retryLock);
            if (retrySince.empty())
                return;
        }

        uint32 const now = getMSTime();
        if (lastRetryMs && getMSTimeDiff(lastRetryMs, now) < RETRY_GAP_MS)
            return;

        lastRetryMs = now;
        std::vector<std::pair<uint32, uint32>> due;
        {
            std::lock_guard<std::mutex> guard(retryLock);
            due.assign(retrySince.begin(), retrySince.end());
        }

        for (auto const& entry : due)
        {
            Player* bot = sRandomPlayerbotMgr->GetPlayerBot(entry.first);
            PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
            Greeting greeting;
            bool done = !botAI || getMSTimeDiff(entry.second, now) > RETRY_FOR_MS || !GreetingFor(botAI, true, greeting) ||
                        !greeting.promotion;
            if (!done)
                done = SayGreeting(botAI, greeting);

            if (done)
            {
                std::lock_guard<std::mutex> guard(retryLock);
                retrySince.erase(entry.first);
            }
        }
    }

    bool GreetingFor(PlayerbotAI* botAI, bool rolledAlready, Greeting& greeting)
    {
        Player* bot = botAI ? botAI->GetBot() : nullptr;
        if (!Enabled() || !BotVoice::Enabled() || !TieredBotAI(bot) || InMatch(bot))
            return false;

        Tier promotedTo;
        if (GroupHasHuman(bot) && PendingPromotion(bot, promotedTo))
        {
            greeting.key = TierLinesPolicy::KeyOf(Kind::Promotion, promotedTo);
            greeting.fallback = TierLinesPolicy::LineOf(TierLinesPolicy::FallbackPool(Kind::Promotion, promotedTo), urand(0, 1000));
            greeting.promotion = true;
            greeting.chancePercent = 100;
            return true;
        }

        Tier const tier = BotSkill::TierOf(bot);
        greeting.key = TierLinesPolicy::KeyOf(Kind::Join, tier);
        greeting.fallback = TierLinesPolicy::LineOf(TierLinesPolicy::FallbackPool(Kind::Join, tier), urand(0, 1000));
        greeting.promotion = false;
        greeting.chancePercent = rolledAlready ? 100 : TierLinesPolicy::ChancePercent(Kind::Join, tier);
        return true;
    }

    bool SayGreeting(PlayerbotAI* botAI, Greeting const& greeting)
    {
        if (!botAI || greeting.key.empty())
            return false;

        // A promotion is said without a roll but not past the voice's gaps: when it cannot be said now the note stays and the
        // caller tries again (the finder manners) or the next human group hears it.
        bool const said = BotVoice::Say(botAI, greeting.key, greeting.fallback, {}, BotVoice::Channel::PARTY,
            greeting.promotion ? BotVoice::Priority::STATED : BotVoice::Priority::CHATTER, greeting.chancePercent);
        if (said && greeting.promotion)
            sRandomPlayerbotMgr->ClearValue(botAI->GetBot(), SkillTierPolicy::KEY_PROMO);

        return said;
    }

    bool OnDuelAnswered(Player* bot, Player* challenger, bool accepted)
    {
        if (!Enabled() || !accepted || !IsHuman(challenger) || challenger == bot)
            return false;

        PlayerbotAI* botAI = TieredBotAI(bot);
        if (!botAI)
            return false;

        DuelHint(botAI, bot, challenger, Kind::DuelAccept);
        return true;
    }

    bool OnDuelEnd(Player* winner, Player* loser, bool decided)
    {
        if (!Enabled() || !decided || !winner || !loser)
            return false;

        Player* bot = nullptr;
        Player* human = nullptr;
        bool botWon = false;
        if (TieredBotAI(winner) && IsHuman(loser))
        {
            bot = winner;
            human = loser;
            botWon = true;
        }
        else if (TieredBotAI(loser) && IsHuman(winner))
        {
            bot = loser;
            human = winner;
        }
        else
            return false;

        DuelHint(GET_PLAYERBOT_AI(bot), bot, human, botWon ? Kind::DuelWin : Kind::DuelLoss);
        return true;
    }
}
