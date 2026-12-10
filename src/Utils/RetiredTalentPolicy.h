/* This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE). */
#ifndef AWARE_BOTS_RETIRED_TALENT_POLICY_H
#define AWARE_BOTS_RETIRED_TALENT_POLICY_H

#include <cstdint>
#include <set>

namespace RetiredTalentPolicy
{
inline bool ShouldSwap(uint32_t held, uint32_t pick, std::set<uint32_t> const& retired)
{
    return held && pick && held != pick && retired.count(held) != 0;
}
}
#endif
