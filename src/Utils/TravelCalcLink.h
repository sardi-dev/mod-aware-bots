/* Pure parsing and acceptance rules for the travel link calculator. */
#ifndef PLAYERBOTS_TRAVEL_CALC_LINK_H
#define PLAYERBOTS_TRAVEL_CALC_LINK_H

#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>

namespace TravelCalcLink
{
struct Arguments
{
    uint32_t from = 0;
    uint32_t to = 0;
    bool both = false;
    bool test = false;
};

inline bool ParseId(std::string const& word, uint32_t& id)
{
    if (word.empty())
        return false;
    uint64_t value = 0;
    for (char c : word)
    {
        if (c < '0' || c > '9')
            return false;
        value = value * 10 + (c - '0');
        if (value > std::numeric_limits<uint32_t>::max())
            return false;
    }
    id = static_cast<uint32_t>(value);
    return true;
}

inline bool Parse(char const* text, Arguments& result)
{
    std::istringstream input(text ? text : "");
    std::string from, to, mode, extra;
    Arguments parsed;
    if (!(input >> from >> to) || !ParseId(from, parsed.from) || !ParseId(to, parsed.to) || parsed.from == parsed.to)
        return false;
    if (input >> mode)
    {
        if (mode == "both")
            parsed.both = true;
        else if (mode == "test")
            parsed.test = true;
        else
            return false;
        if (input >> extra)
            return false;
    }
    result = parsed;
    return true;
}

inline bool Accepted(bool complete, size_t count, double startDistance, double endDistance)
{
    return complete && count >= 1 && std::isfinite(startDistance) && std::isfinite(endDistance) &&
           startDistance >= 0 && startDistance <= 3.0 && endDistance >= 0 && endDistance <= 3.0;
}
}  // namespace TravelCalcLink
#endif
