/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_WORLD_THREAD_POLICY_H
#define AWARE_BOTS_WORLD_THREAD_POLICY_H

// Work that reads or builds another map's terrain, water and heights (a random placement picks its destination map from
// the whole continent list) must not run on a map update thread: another thread may be updating the map it reads, and the
// read can create that map's grids. It runs on the world thread, after the maps finished (PlayerbotWorldThreadProcessor).
namespace WorldThreadPolicy
{
// The caller may do the work itself when it is on the world thread, or when no world thread is known yet: before the first
// world tick (startup) no map thread runs bot AI, and a tool or test that never ticks has no other thread either.
template <class ThreadId>
inline bool RunsNow(ThreadId const& worldThread, ThreadId const& current, ThreadId const& none)
{
    return worldThread == none || worldThread == current;
}
}  // namespace WorldThreadPolicy

#endif
