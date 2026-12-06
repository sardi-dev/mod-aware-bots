/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_BOT_LFM_POLICY_H
#define AWARE_BOTS_BOT_LFM_POLICY_H

#include <cstdint>

// Small decisions of the parties the bots form by hand (Manager/BotLfm.cpp), free of game types so that tests/ can run them.
namespace BotLfmPolicy
{
// A player who asked to join may ask again after `retrySeconds`. The check is made against the time of the previous request,
// before the new request is written down: written first, every request would find itself 0 seconds old and be refused (the bug of
// the first version, where every player who asked to join a recruiting party got "I can't take you for this one").
constexpr bool RetryOpen(bool askedBefore, std::int64_t previousAt, std::int64_t now, std::int64_t retrySeconds)
{
    return !askedBefore || now - previousAt >= retrySeconds;
}
}  // namespace BotLfmPolicy

#endif
