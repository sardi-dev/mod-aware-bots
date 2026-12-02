/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_LOCKED_ACCESS_H
#define AWARE_BOTS_LOCKED_ACCESS_H

#include <mutex>

// A pointer that holds a mutex for the rest of the full expression it appears in: `Guarded()->Call(x)` locks, calls and
// unlocks. The core's singletons are written for one thread, and bot AI runs on every map update thread, so each call
// from the AI goes through one of these (BotLfg.h is the first). The mutex is recursive because one expression may
// reach the same singleton twice (`lfg->GetLFGDungeon(lfg->GetDungeon(guid))`) and because a core call can reach back
// into module code that asks again.
template <class T, class Mutex = std::recursive_mutex>
class LockedAccess
{
public:
    LockedAccess(T* object, Mutex& mutex) : _guard(mutex), _object(object) {}

    T* operator->() const { return _object; }

private:
    std::unique_lock<Mutex> _guard;
    T* _object;
};

#endif
