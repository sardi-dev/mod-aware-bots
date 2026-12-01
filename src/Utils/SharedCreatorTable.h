/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_SHARED_CREATOR_TABLE_H
#define AWARE_BOTS_SHARED_CREATOR_TABLE_H

#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <typeindex>
#include <utility>
#include <unordered_map>

// Name -> creator tables of the strategy, trigger, action and value contexts (NamedObjectContext.h).
//
// Every bot builds its own copy of about 3,000 name -> function pointer entries (the base contexts, about 45 dungeon
// contexts, about 25 raid contexts and the class context), roughly 0.27 MB per bot (heaptrack, 2026-12-01, 500 bots:
// 136 MB under the context constructors), although a context class always fills the same entries and the values are
// plain function pointers. A context fills its table in its constructor, as before; when the owning list adopts the
// finished context, Share() swaps the private table for the one process-wide table of that context class (the first
// instance donates its table, later ones drop theirs). Reads then go to the shared table. A write to a shared table
// (the merged list of an engine, say) copies it first, so no bot can change what another bot reads.
namespace SharedCreators
{
template <class Creator>
class Table
{
public:
    using Map = std::unordered_map<std::string, Creator>;
    using const_iterator = typename Map::const_iterator;

    // The writers: context constructors, and the engine's merged action node list.
    Creator& operator[](std::string const& key) { return Writable()[key]; }
    Creator& operator[](std::string&& key) { return Writable()[std::move(key)]; }

    const_iterator find(std::string const& key) const { return View().find(key); }
    const_iterator begin() const { return View().begin(); }
    const_iterator end() const { return View().end(); }
    std::size_t count(std::string const& key) const { return View().count(key); }
    std::size_t size() const { return View().size(); }
    bool empty() const { return View().empty(); }

    void clear()
    {
        own.clear();
        shared.reset();
    }

    // Replaces the private entries with the process-wide table of `type`. The first caller for a type registers its own
    // entries as that table; the entries of a later caller are dropped. An empty table stays private.
    void Share(std::type_index type)
    {
        if (shared || own.empty())
            return;

        std::lock_guard<std::mutex> guard(RegistryLock());
        std::shared_ptr<Map const>& slot = Registry()[type];
        if (!slot)
            slot = std::make_shared<Map const>(std::move(own));

        shared = slot;
        // moved-from maps are valid but not guaranteed empty; swap with a fresh one to give the buckets back as well
        Map().swap(own);
    }

    // Takes over another table's entries without copying them when this one is empty (a strategy's list holds the
    // entries of its one factory); otherwise the entries are copied in, a later key overriding an earlier one.
    void Merge(Table const& other)
    {
        if (other.empty())
            return;

        if (empty() && other.shared)
        {
            shared = other.shared;
            return;
        }

        Map& target = Writable();
        for (auto const& entry : other.View())
            target[entry.first] = entry.second;
    }

    bool IsShared() const { return shared != nullptr; }

private:
    Map const& View() const { return shared ? *shared : own; }

    Map& Writable()
    {
        if (shared)
        {
            own = *shared;
            shared.reset();
        }

        return own;
    }

    // One registry per creator type: the lists of each kind of object (Strategy, Trigger, Action, Value, ActionNode)
    // have their own function pointer type.
    static std::unordered_map<std::type_index, std::shared_ptr<Map const>>& Registry()
    {
        static std::unordered_map<std::type_index, std::shared_ptr<Map const>> registry;
        return registry;
    }

    static std::mutex& RegistryLock()
    {
        static std::mutex lock;
        return lock;
    }

    Map own;
    std::shared_ptr<Map const> shared;
};
}  // namespace SharedCreators

#endif
