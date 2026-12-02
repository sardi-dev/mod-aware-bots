/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_BOUNDED_CACHE_H
#define AWARE_BOTS_BOUNDED_CACHE_H

#include <cstddef>
#include <mutex>
#include <unordered_map>

// A small answer cache that several map threads may ask. A value of zero means "no answer" and is never kept, so a lookup
// that found nothing is asked again; when the cache reaches its limit it starts over, so it can never grow without bound.
// The loader runs outside the lock (it may query the database), so two threads that miss together both load; they store
// the same answer.
template <class Key, class Value, std::size_t Limit>
class BoundedCache
{
public:
    template <class Loader>
    Value GetOrLoad(Key const& key, Loader load)
    {
        {
            std::lock_guard<std::mutex> guard(_mutex);
            auto const found = _values.find(key);
            if (found != _values.end())
                return found->second;
        }

        Value const value = load();
        if (value == Value())
            return value;

        std::lock_guard<std::mutex> guard(_mutex);
        if (_values.size() >= Limit)
            _values.clear();
        _values[key] = value;
        return value;
    }

    // For a value that changed: the next question loads it again.
    void Erase(Key const& key)
    {
        std::lock_guard<std::mutex> guard(_mutex);
        _values.erase(key);
    }

    std::size_t Size() const
    {
        std::lock_guard<std::mutex> guard(_mutex);
        return _values.size();
    }

private:
    mutable std::mutex _mutex;
    std::unordered_map<Key, Value> _values;
};

#endif
