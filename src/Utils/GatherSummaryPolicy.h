/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GATHER_SUMMARY_POLICY_H
#define AWARE_BOTS_GATHER_SUMMARY_POLICY_H

#include <cstdint>
#include <set>
#include <string>

// BT-779: gathering left no trail in the log (the [GATHER] line is a DEBUG line gated on a group with a player), so a live check
// of "do the gatherers gather" had to read skill rows twice. The bots count their gathers here and the server writes one INFO
// line per window: nodes gathered and skill points gained, by skill, with how many bots did it. Counters only, no line per bot.
namespace GatherSummaryPolicy
{
enum class Kind : uint8_t
{
    Herbalism = 0,
    Mining,
    Fishing,
    Skinning,
    Count
};

constexpr size_t KIND_COUNT = size_t(Kind::Count);

constexpr uint32_t SkillOf(Kind kind)
{
    switch (kind)
    {
        case Kind::Herbalism: return 182;
        case Kind::Mining: return 186;
        case Kind::Fishing: return 356;
        case Kind::Skinning: return 393;
        case Kind::Count: break;
    }
    return 0;
}

constexpr char const* Name(Kind kind)
{
    switch (kind)
    {
        case Kind::Herbalism: return "herbalism";
        case Kind::Mining: return "mining";
        case Kind::Fishing: return "fishing";
        case Kind::Skinning: return "skinning";
        case Kind::Count: break;
    }
    return "none";
}

// The points a bot gained in a skill since the value last seen. The first sighting has no earlier value and counts nothing;
// a lower value (a reset) counts nothing either.
constexpr uint32_t SkillGain(bool seenBefore, uint32_t before, uint32_t now)
{
    return seenBefore && now > before ? now - before : 0;
}

constexpr uint32_t DEFAULT_WINDOW_SECONDS = 3600;

// The window ends when its length is up; a clock that went back ends it too. A window of 0 seconds switches the line off.
constexpr bool WindowDue(std::uint32_t seconds, std::uint32_t startedAt, std::uint32_t now)
{
    return seconds && (now < startedAt || now - startedAt >= seconds);
}

struct Window
{
    std::uint64_t nodes[KIND_COUNT] = {};
    std::uint64_t points[KIND_COUNT] = {};
    std::set<std::uint32_t> bots[KIND_COUNT];

    void Record(Kind kind, std::uint32_t botLow, std::uint32_t pointsGained)
    {
        size_t const i = size_t(kind);
        if (i >= KIND_COUNT)
            return;
        ++nodes[i];
        points[i] += pointsGained;
        bots[i].insert(botLow);
    }

    std::uint64_t TotalNodes() const
    {
        std::uint64_t sum = 0;
        for (std::uint64_t n : nodes)
            sum += n;
        return sum;
    }
};

inline std::string Line(Window const& window, std::uint32_t seconds)
{
    std::set<std::uint32_t> all;
    std::uint64_t points = 0;
    for (size_t i = 0; i < KIND_COUNT; ++i)
    {
        all.insert(window.bots[i].begin(), window.bots[i].end());
        points += window.points[i];
    }

    std::string line = "[GATHER] summary: window=" + std::to_string(seconds) + "s nodes=" + std::to_string(window.TotalNodes()) +
                       " bots=" + std::to_string(all.size()) + " points=" + std::to_string(points);
    for (size_t i = 0; i < KIND_COUNT; ++i)
        line += std::string(" ") + Name(Kind(i)) + "=" + std::to_string(window.nodes[i]) + "/" +
                std::to_string(window.bots[i].size()) + "/" + std::to_string(window.points[i]);
    line += " (per skill: nodes/bots/points)";
    return line;
}
}  // namespace GatherSummaryPolicy

#endif
