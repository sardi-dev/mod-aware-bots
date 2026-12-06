/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"
#include "TierLinesPolicy.h"

#include <fstream>
#include <set>
#include <sstream>
#include <string>

using BotSkillMath::Tier;
using TierLinesPolicy::Kind;

namespace
{
constexpr Kind ALL_KINDS[] = { Kind::Join, Kind::DuelAccept, Kind::DuelWin, Kind::DuelLoss, Kind::Promotion };
constexpr Tier ALL_TIERS[] = { Tier::EXPERT, Tier::GOOD, Tier::CASUAL };

bool HasPool(Kind kind, Tier tier)
{
    if (kind == Kind::DuelAccept)
        return tier != Tier::EXPERT;
    if (kind == Kind::Promotion)
        return tier != Tier::CASUAL;
    return true;
}
}  // namespace

TEST(tier_lines_chances_follow_the_speaking_rules)
{
    for (Tier tier : ALL_TIERS)
    {
        CHECK(TierLinesPolicy::ChancePercent(Kind::Join, tier) == 60);
        CHECK(TierLinesPolicy::ChancePercent(Kind::DuelWin, tier) == 40);
        CHECK(TierLinesPolicy::ChancePercent(Kind::DuelLoss, tier) == 40);
        CHECK(TierLinesPolicy::ChancePercent(Kind::Promotion, tier) == 100);
    }

    // The accept line: 35 percent for casual and good bots, never for an expert (it stays silent).
    CHECK(TierLinesPolicy::ChancePercent(Kind::DuelAccept, Tier::CASUAL) == 35);
    CHECK(TierLinesPolicy::ChancePercent(Kind::DuelAccept, Tier::GOOD) == 35);
    CHECK(TierLinesPolicy::ChancePercent(Kind::DuelAccept, Tier::EXPERT) == 0);
}

TEST(tier_lines_an_expert_never_says_a_duel_accept_line)
{
    for (std::uint32_t roll = 0; roll <= 101; ++roll)
        CHECK(!TierLinesPolicy::Speaks(Kind::DuelAccept, Tier::EXPERT, roll));
}

TEST(tier_lines_the_roll_boundaries)
{
    CHECK(TierLinesPolicy::Speaks(Kind::DuelAccept, Tier::CASUAL, 1));
    CHECK(TierLinesPolicy::Speaks(Kind::DuelAccept, Tier::CASUAL, 35));
    CHECK(!TierLinesPolicy::Speaks(Kind::DuelAccept, Tier::CASUAL, 36));
    CHECK(!TierLinesPolicy::Speaks(Kind::DuelAccept, Tier::CASUAL, 0));
    CHECK(TierLinesPolicy::Speaks(Kind::DuelWin, Tier::GOOD, 40));
    CHECK(!TierLinesPolicy::Speaks(Kind::DuelWin, Tier::GOOD, 41));
    // The promotion line is the exception to the roll: every roll speaks.
    for (std::uint32_t roll = 1; roll <= 100; ++roll)
        CHECK(TierLinesPolicy::Speaks(Kind::Promotion, Tier::GOOD, roll));
}

TEST(tier_lines_the_hint_cooldown_is_one_minute_per_pair)
{
    std::uint32_t const gap = TierLinesPolicy::DUEL_HINT_COOLDOWN_MS;
    CHECK(gap == 60000);
    CHECK(TierLinesPolicy::CooldownOver(false, 0, 0, gap));
    CHECK(!TierLinesPolicy::CooldownOver(true, 1000, 1000, gap));
    CHECK(!TierLinesPolicy::CooldownOver(true, 1000, 60999, gap));
    CHECK(TierLinesPolicy::CooldownOver(true, 1000, 61000, gap));
    // The millisecond clock wraps around: 61 seconds after a stamp taken 1 second before the wrap.
    CHECK(TierLinesPolicy::CooldownOver(true, 0xFFFFFC18u, 60000, gap));
    CHECK(!TierLinesPolicy::CooldownOver(true, 0xFFFFFC18u, 20000, gap));
}

TEST(tier_lines_keys_name_the_pool_of_the_moment_and_the_tier)
{
    CHECK(TierLinesPolicy::KeyOf(Kind::Join, Tier::CASUAL) == "tier_join_casual");
    CHECK(TierLinesPolicy::KeyOf(Kind::Join, Tier::GOOD) == "tier_join_good");
    CHECK(TierLinesPolicy::KeyOf(Kind::Join, Tier::EXPERT) == "tier_join_expert");
    CHECK(TierLinesPolicy::KeyOf(Kind::DuelAccept, Tier::CASUAL) == "tier_duel_accept_casual");
    CHECK(TierLinesPolicy::KeyOf(Kind::DuelAccept, Tier::GOOD) == "tier_duel_accept_good");
    CHECK(TierLinesPolicy::KeyOf(Kind::DuelAccept, Tier::EXPERT).empty());
    CHECK(TierLinesPolicy::KeyOf(Kind::DuelWin, Tier::EXPERT) == "tier_duel_win_expert");
    CHECK(TierLinesPolicy::KeyOf(Kind::DuelLoss, Tier::GOOD) == "tier_duel_loss_good");
    CHECK(TierLinesPolicy::KeyOf(Kind::Promotion, Tier::GOOD) == "tier_promo_good");
    CHECK(TierLinesPolicy::KeyOf(Kind::Promotion, Tier::EXPERT) == "tier_promo_expert");
    CHECK(TierLinesPolicy::KeyOf(Kind::Promotion, Tier::CASUAL).empty());
}

TEST(tier_lines_every_pool_has_twelve_lines_and_the_key_matches_the_pool)
{
    for (Kind kind : ALL_KINDS)
        for (Tier tier : ALL_TIERS)
        {
            TierLinesText::Pool const pool = TierLinesPolicy::FallbackPool(kind, tier);
            if (HasPool(kind, tier))
            {
                CHECK(pool.count == 12);
                CHECK(!TierLinesPolicy::KeyOf(kind, tier).empty());
            }
            else
            {
                CHECK(pool.count == 0);
                CHECK(TierLinesPolicy::KeyOf(kind, tier).empty());
                CHECK(TierLinesPolicy::LineOf(pool, 7).empty());
            }
        }
}

TEST(tier_lines_the_pools_are_clean_and_distinct)
{
    std::set<std::string> seen;
    for (Kind kind : ALL_KINDS)
        for (Tier tier : ALL_TIERS)
        {
            TierLinesText::Pool const pool = TierLinesPolicy::FallbackPool(kind, tier);
            std::set<std::string> inPool;
            for (std::size_t i = 0; i < pool.count; ++i)
            {
                std::string const line = pool.lines[i];
                CHECK(!line.empty());
                CHECK(line.size() <= 120);  // one chat line, far under the 255 characters the client sends
                CHECK(inPool.insert(line).second);  // no line twice in a pool
                // No dash characters of the long kind, no double quotes or backslashes (the SQL rows and the strings stay plain).
                CHECK(line.find("\xE2\x80\x94") == std::string::npos);
                CHECK(line.find("\xE2\x80\x93") == std::string::npos);
                CHECK(line.find('"') == std::string::npos);
                CHECK(line.find('\\') == std::string::npos);
                // A hint never names the tier or says it plainly.
                CHECK(line.find("casual") == std::string::npos);
                CHECK(line.find("expert") == std::string::npos);
                CHECK(line.find("tier") == std::string::npos);
                seen.insert(line);
            }
        }

    // 11 pools of 12 and 2 promotion pools of 12: 156 lines, none shared between pools.
    CHECK(seen.size() == 12u * 13u);

    // The role decline pool: no tier words, no dashes, short, none shared with the pools above.
    TierLinesText::Pool const decline = TierLinesText::DECLINE_ROLE_POOL;
    CHECK(decline.count == 8);
    for (std::size_t i = 0; i < decline.count; ++i)
    {
        std::string const line = decline.lines[i];
        CHECK(!line.empty() && line.size() <= 120);
        CHECK(seen.insert(line).second);
        CHECK(line.find("casual") == std::string::npos);
        CHECK(line.find("expert") == std::string::npos);
        CHECK(line.find("tier") == std::string::npos);
        CHECK(line.find("\xE2\x80\x94") == std::string::npos);
        CHECK(line.find("\xE2\x80\x93") == std::string::npos);
        CHECK(line.find('"') == std::string::npos && line.find('\\') == std::string::npos);
    }
}

TEST(tier_lines_a_line_is_taken_from_the_pool_by_pick_and_wraps)
{
    TierLinesText::Pool const pool = TierLinesPolicy::FallbackPool(Kind::Join, Tier::GOOD);
    CHECK(TierLinesPolicy::LineOf(pool, 0) == "hey everyone :)");
    CHECK(TierLinesPolicy::LineOf(pool, 12) == TierLinesPolicy::LineOf(pool, 0));
    CHECK(TierLinesPolicy::LineOf(pool, 13) == TierLinesPolicy::LineOf(pool, 1));
    CHECK(TierLinesPolicy::LineOf(pool, 0xFFFFFFFFu) == TierLinesPolicy::LineOf(pool, 0xFFFFFFFFu % 12));
}

TEST(tier_lines_the_tone_follows_the_tier)
{
    // The duel hints of the ADR: casual and good bots pre-justify and cheer; an expert gloats mildly and excuses a loss.
    auto contains = [](TierLinesText::Pool const& pool, char const* needle)
    {
        for (std::size_t i = 0; i < pool.count; ++i)
            if (std::string(pool.lines[i]).find(needle) != std::string::npos)
                return true;
        return false;
    };

    CHECK(contains(TierLinesPolicy::FallbackPool(Kind::DuelWin, Tier::CASUAL), "WOW! I'm getting better at this"));
    CHECK(contains(TierLinesPolicy::FallbackPool(Kind::DuelWin, Tier::EXPERT), "Don't feel bad"));
    CHECK(contains(TierLinesPolicy::FallbackPool(Kind::DuelLoss, Tier::EXPERT), "lag"));
    CHECK(contains(TierLinesPolicy::FallbackPool(Kind::DuelAccept, Tier::CASUAL), "go easy on me"));
}

TEST(tier_lines_the_text_table_rows_are_the_lines_in_code)
{
    // The module SQL and the fallback arrays are one text: every line of a pool is a row of its name, and the file holds no more.
    std::string const here = __FILE__;
    std::string const sqlPath = here.substr(0, here.find_last_of("/\\") + 1) +
        "../sql/playerbots/updates/db_playerbots/2026_12_06_00.sql";
    std::ifstream file(sqlPath);
    CHECK(file.good());
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string const sql = buffer.str();

    std::size_t expected = 0;
    for (Kind kind : ALL_KINDS)
        for (Tier tier : ALL_TIERS)
        {
            TierLinesText::Pool const pool = TierLinesPolicy::FallbackPool(kind, tier);
            for (std::size_t i = 0; i < pool.count; ++i)
            {
                std::string escaped;
                for (char c : std::string(pool.lines[i]))
                    escaped += c == '\'' ? std::string("''") : std::string(1, c);
                std::string const row = "('" + TierLinesPolicy::KeyOf(kind, tier) + "', '" + escaped + "', 0, 0,";
                CHECK(sql.find(row) != std::string::npos);
                ++expected;
            }
        }

    TierLinesText::Pool const decline = TierLinesText::DECLINE_ROLE_POOL;
    for (std::size_t i = 0; i < decline.count; ++i)
    {
        std::string escaped;
        for (char c : std::string(decline.lines[i]))
            escaped += c == '\'' ? std::string("''") : std::string(1, c);
        CHECK(sql.find("('" + std::string(TierLinesPolicy::DECLINE_ROLE_KEY) + "', '" + escaped + "', 0, 0,") != std::string::npos);
        ++expected;
    }

    std::size_t rows = 0;
    for (std::size_t at = sql.find("\n('tier_"); at != std::string::npos; at = sql.find("\n('tier_", at + 1))
        ++rows;
    CHECK(rows == expected);
    CHECK(sql.find("\xE2\x80\x94") == std::string::npos);
    CHECK(sql.find("\xE2\x80\x93") == std::string::npos);
}

TEST(tier_lines_the_role_decline_line_wraps_over_its_pool)
{
    CHECK(!TierLinesPolicy::DeclineRoleLine(0).empty());
    CHECK(TierLinesPolicy::DeclineRoleLine(0) == TierLinesPolicy::DeclineRoleLine(8));
    CHECK(TierLinesPolicy::DeclineRoleLine(3) == TierLinesPolicy::DeclineRoleLine(11));
    CHECK(TierLinesPolicy::DeclineRoleLine(0) != TierLinesPolicy::DeclineRoleLine(1));
}
