/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_SKILL_TIER_POLICY_H
#define AWARE_BOTS_SKILL_TIER_POLICY_H

#include "BotSkillMath.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <map>
#include <string>

// The tier a bot plays at once promotions exist (ADR 0037). A bot starts at the tier its GUID gives it (BotSkillMath.h);
// a promotion earned by real experience is stored for it, and the bot plays at the better of the two, never lower.
// Free of game types, so tests/ can run it.
namespace SkillTierPolicy
{
using BotSkillMath::Tier;

// The bot's saved values (RandomPlayerbotMgr events, one row each per bot).
constexpr char const* KEY_TIER = "skill_tier";      // value: CodeOf(promoted tier); missing for a bot that was never promoted
constexpr char const* KEY_CHECK = "skill_check";    // value: unix seconds of the last weekly check; data: the snapshot (Stats)
constexpr char const* KEY_CLEARS = "skill_clears";  // value: dungeon runs this bot finished (the module counts them)
constexpr char const* KEY_PROMO = "skill_promo";    // value: CodeOf(new tier) while the bot still has to tell a human group

// A saved value of this module outlives the eight hours SetValue keeps one: ten years, which fits the column (INT). After the ten
// years a stored tier lapses and the bot is back at its seeded tier; no bot of this server lives that long between promotions.
constexpr std::uint32_t STORED_LIFETIME_SECONDS = 10u * 365u * 24u * 3600u;

constexpr std::uint32_t CODE_NONE = 0;

// 1 expert, 2 good, 3 casual: zero stays "nothing stored".
constexpr std::uint32_t CodeOf(Tier tier)
{
    return static_cast<std::uint32_t>(tier) + 1;
}

inline bool TierFromCode(std::uint32_t code, Tier& tier)
{
    if (code < CodeOf(Tier::EXPERT) || code > CodeOf(Tier::CASUAL))
        return false;

    tier = static_cast<Tier>(code - 1);
    return true;
}

// The better of two tiers (the enum counts down from expert).
constexpr Tier Better(Tier first, Tier second)
{
    return static_cast<std::uint8_t>(first) <= static_cast<std::uint8_t>(second) ? first : second;
}

// The tier a bot plays at: its seeded tier, or the stored one when that is better. A stored value that is not a code
// (damage in the table) counts as nothing.
inline Tier Effective(Tier seeded, std::uint32_t storedCode)
{
    Tier stored;
    return TierFromCode(storedCode, stored) ? Better(seeded, stored) : seeded;
}

// A promotion goes one step up, never down and never sideways.
constexpr bool IsPromotion(Tier from, Tier to)
{
    return static_cast<std::uint8_t>(to) < static_cast<std::uint8_t>(from);
}

constexpr Tier NextUp(Tier tier)
{
    return tier == Tier::CASUAL ? Tier::GOOD : Tier::EXPERT;
}

// The tier of one bot for the session, read once from its saved values (BotSkill.cpp) and kept on its PlayerbotAI, so the
// hundred-odd decisions that ask for it on every AI tick cost one atomic read. Written on the first ask and on a promotion
// (world thread) and read on the map threads.
struct Cache
{
    std::atomic<std::uint32_t> code{ CODE_NONE };  // CodeOf(tier), or CODE_NONE while nothing was read
};

// ---------------------------------------------------------------------------------------------------------------------
// Promotion by real experience (ADR 0037 point 5). Levels never count. The statistics are the ones the core keeps for every
// character (achievement criteria progress) plus the dungeon runs the module counts; the weekly check compares them with the
// numbers saved at the bot's last promotion or at its first check.
// ---------------------------------------------------------------------------------------------------------------------

// What a bot has done, in counts.
struct Stats
{
    std::uint32_t duelWins = 0;    // ACHIEVEMENT_CRITERIA_TYPE_WIN_DUEL (76)
    std::uint32_t duelLosses = 0;  // ACHIEVEMENT_CRITERIA_TYPE_LOSE_DUEL (77)
    std::uint32_t bgWins = 0;      // ACHIEVEMENT_CRITERIA_TYPE_WIN_BG (1), one count per battleground map
    std::uint32_t arenaWins = 0;   // ACHIEVEMENT_CRITERIA_TYPE_WIN_ARENA (32) per map, WIN_RATED_ARENA (37): the core counts rated matches only
    std::uint32_t bossKills = 0;   // ACHIEVEMENT_CRITERIA_TYPE_KILL_CREATURE (0) of a boss (IsBossCreature), one count per boss
    std::uint32_t clears = 0;      // finished dungeon runs (KEY_CLEARS)

    bool operator==(Stats const& other) const
    {
        return duelWins == other.duelWins && duelLosses == other.duelLosses && bgWins == other.bgWins &&
               arenaWins == other.arenaWins && bossKills == other.bossKills && clears == other.clears;
    }
};

// The experience since the snapshot: every count saturates at zero (a statistic the core reset reads as nothing new).
inline Stats Since(Stats const& now, Stats const& then)
{
    auto minus = [](std::uint32_t a, std::uint32_t b) { return a > b ? a - b : 0u; };
    Stats delta;
    delta.duelWins = minus(now.duelWins, then.duelWins);
    delta.duelLosses = minus(now.duelLosses, then.duelLosses);
    delta.bgWins = minus(now.bgWins, then.bgWins);
    delta.arenaWins = minus(now.arenaWins, then.arenaWins);
    delta.bossKills = minus(now.bossKills, then.bossKills);
    delta.clears = minus(now.clears, then.clears);
    return delta;
}

// The snapshot as a short string for the bot's saved data (a varchar of 255): "duelWins:duelLosses:bg:arena:boss:clears".
inline std::string Encode(Stats const& stats)
{
    return std::to_string(stats.duelWins) + ":" + std::to_string(stats.duelLosses) + ":" + std::to_string(stats.bgWins) +
           ":" + std::to_string(stats.arenaWins) + ":" + std::to_string(stats.bossKills) + ":" +
           std::to_string(stats.clears);
}

// False (and `stats` untouched) for anything but six non-negative numbers separated by colons.
inline bool Decode(std::string const& text, Stats& stats)
{
    std::uint32_t values[6];
    std::size_t at = 0;
    for (int field = 0; field < 6; ++field)
    {
        std::size_t const end = field < 5 ? text.find(':', at) : text.size();
        if (end == std::string::npos || end == at || end - at > 10)
            return false;

        std::uint64_t value = 0;
        for (std::size_t i = at; i < end; ++i)
        {
            if (text[i] < '0' || text[i] > '9')
                return false;
            value = value * 10 + std::uint64_t(text[i] - '0');
        }
        if (value > 0xFFFFFFFFull)
            return false;

        values[field] = static_cast<std::uint32_t>(value);
        at = end + 1;
    }

    stats.duelWins = values[0];
    stats.duelLosses = values[1];
    stats.bgWins = values[2];
    stats.arenaWins = values[3];
    stats.bossKills = values[4];
    stats.clears = values[5];
    return true;
}

// The statistic a criteria progress row feeds (by the criteria's type), or None.
enum class Source : std::uint8_t
{
    None,
    DuelWin,
    DuelLoss,
    BgWin,
    ArenaWinMap,    // WIN_ARENA, the asset is the arena map
    ArenaWinRated,  // WIN_RATED_ARENA
    BossKill        // KILL_CREATURE, the asset is the creature entry; counts only for a boss
};

// The ids of AchievementCriteriaTypes (DBCEnums.h); BotSkillPromotion.cpp checks they still match.
constexpr std::uint32_t CRITERIA_KILL_CREATURE = 0;
constexpr std::uint32_t CRITERIA_WIN_BG = 1;
constexpr std::uint32_t CRITERIA_WIN_ARENA = 32;
constexpr std::uint32_t CRITERIA_WIN_RATED_ARENA = 37;
constexpr std::uint32_t CRITERIA_WIN_DUEL = 76;
constexpr std::uint32_t CRITERIA_LOSE_DUEL = 77;

// `bossAsset` says whether a KILL_CREATURE criteria's creature is a boss: the caller looks the template up.
inline Source SourceOf(std::uint32_t criteriaType, bool bossAsset)
{
    switch (criteriaType)
    {
        case CRITERIA_WIN_DUEL: return Source::DuelWin;
        case CRITERIA_LOSE_DUEL: return Source::DuelLoss;
        case CRITERIA_WIN_BG: return Source::BgWin;
        case CRITERIA_WIN_ARENA: return Source::ArenaWinMap;
        case CRITERIA_WIN_RATED_ARENA: return Source::ArenaWinRated;
        case CRITERIA_KILL_CREATURE: return bossAsset ? Source::BossKill : Source::None;
        default: return Source::None;
    }
}

// A creature that is a dungeon or raid boss: a world boss rank, a creature whose kill binds the instance, or the boss type
// flag (CREATURE_ELITE_WORLDBOSS 3, CREATURE_FLAG_EXTRA_INSTANCE_BIND 0x1, CREATURE_TYPEFLAGS_BOSS 0x4).
constexpr bool IsBossCreature(std::uint32_t rank, std::uint32_t flagsExtra, std::uint32_t typeFlags)
{
    return rank == 3 || (flagsExtra & 0x1u) != 0 || (typeFlags & 0x4u) != 0;
}

// Folds the criteria progress rows of one bot into Stats. Several criteria (one per achievement) count the same thing: the
// duel wins of one bot sit in each of them, a battleground win in every criteria of that map. So each (source, asset) takes
// the largest counter, and only different assets add up (battleground maps, arena maps, bosses).
class Gatherer
{
public:
    void Add(Source source, std::uint32_t asset, std::uint64_t counter)
    {
        if (source == Source::None)
            return;

        std::uint64_t& slot = _best[(static_cast<std::uint64_t>(source) << 32) | asset];
        slot = std::max(slot, counter);
    }

    Stats Result() const
    {
        Stats stats;
        std::uint64_t arenaMap = 0;
        std::uint64_t arenaRated = 0;
        std::uint64_t bg = 0;
        std::uint64_t boss = 0;
        std::uint64_t duelWin = 0;
        std::uint64_t duelLoss = 0;
        for (auto const& entry : _best)
        {
            switch (static_cast<Source>(entry.first >> 32))
            {
                case Source::DuelWin: duelWin = std::max(duelWin, entry.second); break;
                case Source::DuelLoss: duelLoss = std::max(duelLoss, entry.second); break;
                case Source::BgWin: bg += entry.second; break;
                case Source::ArenaWinMap: arenaMap += entry.second; break;
                case Source::ArenaWinRated: arenaRated = std::max(arenaRated, entry.second); break;
                case Source::BossKill: boss += entry.second; break;
                case Source::None: break;
            }
        }

        stats.duelWins = Clamp(duelWin);
        stats.duelLosses = Clamp(duelLoss);
        stats.bgWins = Clamp(bg);
        stats.arenaWins = Clamp(std::max(arenaMap, arenaRated));
        stats.bossKills = Clamp(boss);
        return stats;
    }

private:
    static std::uint32_t Clamp(std::uint64_t value)
    {
        return value > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<std::uint32_t>(value);
    }

    std::map<std::uint64_t, std::uint64_t> _best;
};

// A finished dungeon run counts once per instance: the same group that runs a second dungeon counts again, and a bot that stands
// outside an instance (id 0) counts nothing.
constexpr bool CountsRun(std::uint32_t instanceId, std::uint32_t lastCountedInstance)
{
    return instanceId != 0 && instanceId != lastCountedInstance;
}

// What the weekly check does for a bot now (ADR 0037: once a week; the first check only takes the snapshot).
enum class Step : std::uint8_t
{
    Wait,      // the last check is younger than the interval
    Seed,      // never checked: take the snapshot, promote nothing
    Evaluate   // compare with the snapshot
};

inline Step NextStep(std::uint32_t now, std::uint32_t lastCheck, bool haveSnapshot, std::uint32_t intervalSeconds)
{
    if (lastCheck == 0 || !haveSnapshot)
        return Step::Seed;

    // A clock that went back must not freeze the bot for years: due again after one interval from the later reading.
    if (now < lastCheck)
        return Step::Wait;

    return now - lastCheck >= intervalSeconds ? Step::Evaluate : Step::Wait;
}

// How demanding the promotion is. Points per kind of experience; the sum has to reach the score of the step.
struct PromotionConfig
{
    std::uint32_t clearPoints = 10;     // per finished dungeon run
    std::uint32_t bossPoints = 2;       // per boss kill the core counts (achievement criteria exist for only a share of the bosses)
    std::uint32_t duelPoints = 1;       // per duel won, while the win rate holds
    std::uint32_t bgPoints = 8;         // per battleground won
    std::uint32_t arenaPoints = 12;     // per arena match won
    std::uint32_t goodScore = 300;      // casual to good
    std::uint32_t expertScore = 900;    // good to expert
    std::uint32_t sourceCapPercent = 50;     // one kind of experience adds at most this share of the score needed
    std::uint32_t minDuels = 20;             // decided duels since the snapshot before the win rate counts
    std::uint32_t goodDuelWinPercent = 55;   // win rate the duels need for the step to good
    std::uint32_t expertDuelWinPercent = 65; // and for the step to expert
    std::uint32_t neverGrowPercent = 25;     // of the casual bots stay casual for good (by guid)
    std::uint32_t expertMarginPercent = 5;   // experts may stand this far over their share before promotions to expert stop
};

struct Score
{
    std::uint32_t clears = 0;
    std::uint32_t bosses = 0;
    std::uint32_t duels = 0;
    std::uint32_t bgs = 0;
    std::uint32_t arenas = 0;
    std::uint32_t total = 0;
    std::uint32_t needed = 0;
};

// The points of the experience `delta` for the step from `from` to the next tier. Each kind is capped, so the score cannot
// come from one kind alone (the owner's example: dozens of dungeon clears plus PvP wins).
inline Score ScoreOf(Stats const& delta, PromotionConfig const& config, Tier from)
{
    bool const toExpert = from == Tier::GOOD;
    Score score;
    score.needed = toExpert ? config.expertScore : config.goodScore;
    std::uint64_t const cap = std::uint64_t(score.needed) * std::min(100u, config.sourceCapPercent) / 100;
    auto points = [cap](std::uint32_t count, std::uint32_t each)
    {
        return static_cast<std::uint32_t>(std::min<std::uint64_t>(cap, std::uint64_t(count) * each));
    };

    score.clears = points(delta.clears, config.clearPoints);
    score.bosses = points(delta.bossKills, config.bossPoints);
    score.bgs = points(delta.bgWins, config.bgPoints);
    score.arenas = points(delta.arenaWins, config.arenaPoints);

    // Duels count only with a decent record: a bot that wins as often as it loses has learned nothing a duel shows.
    std::uint64_t const decided = std::uint64_t(delta.duelWins) + delta.duelLosses;
    std::uint32_t const rate = toExpert ? config.expertDuelWinPercent : config.goodDuelWinPercent;
    if (decided >= config.minDuels && std::uint64_t(delta.duelWins) * 100 >= decided * rate)
        score.duels = points(delta.duelWins, config.duelPoints);

    score.total = score.clears + score.bosses + score.duels + score.bgs + score.arenas;
    return score;
}

// A fixed share of the casual bots never grows: decided by the guid alone (the same bot every time), independent of the
// guid's seeded tier, so a share of the casual bots has it.
inline bool NeverGrows(std::uint32_t guidLow, std::uint32_t percent)
{
    constexpr std::uint32_t SALT = 0x5bd1e995u;
    return BotSkillMath::Mix(guidLow ^ SALT) % 100 < std::min(100u, percent);
}

// Room for one more expert: with this promotion the experts among the bots counted (the online random bots) stay at or under
// the share plus the margin, so a small population cannot overshoot by one (4 bots, a cap of 25 percent: one expert, not two).
inline bool ExpertRoom(std::uint32_t experts, std::uint32_t counted, std::uint32_t sharePercent, std::uint32_t marginPercent)
{
    return (std::uint64_t(experts) + 1) * 100 <= std::uint64_t(counted) * (std::uint64_t(sharePercent) + marginPercent);
}

enum class Outcome : std::uint8_t
{
    Stays,        // not enough experience yet
    Promoted,
    TopTier,      // already an expert
    NeverGrows,   // a casual bot that stays casual
    ExpertsFull   // enough for expert but the experts are at their share plus the margin
};

struct Decision
{
    Outcome outcome = Outcome::Stays;
    Tier tier = Tier::CASUAL;  // the tier after the check
    Score score;
};

// One step per check at most. `neverGrows` and `expertRoom` come from NeverGrows() and ExpertRoom().
inline Decision Decide(Tier current, Stats const& delta, PromotionConfig const& config, bool neverGrows, bool expertRoom)
{
    Decision decision;
    decision.tier = current;
    if (current == Tier::EXPERT)
    {
        decision.outcome = Outcome::TopTier;
        return decision;
    }

    if (current == Tier::CASUAL && neverGrows)
    {
        decision.outcome = Outcome::NeverGrows;
        return decision;
    }

    decision.score = ScoreOf(delta, config, current);
    if (decision.score.total < decision.score.needed)
        return decision;

    if (current == Tier::GOOD && !expertRoom)
    {
        decision.outcome = Outcome::ExpertsFull;
        return decision;
    }

    decision.outcome = Outcome::Promoted;
    decision.tier = NextUp(current);
    return decision;
}
}  // namespace SkillTierPolicy

#endif
