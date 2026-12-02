/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * A door-type game object is not always a door: the Utgarde Keep forge fires (Doodad_VR_ForgeFire_First, _Second, _Third) are
 * door-type objects that only toggle a flame, and their closed-state collision is a slab 59 yd long (map 574). The proof run
 * of 2026-12-01 (build 71) held the tank 3 minutes in front of it: "waits at closed door 186692", "reach-failed: move refused".
 * Free of game types for tests/.
 */

#ifndef MOD_AWARE_BOTS_DOOR_BARRIER_POLICY_H
#define MOD_AWARE_BOTS_DOOR_BARRIER_POLICY_H

#include <cctype>
#include <string>

namespace DoorBarrierPolicy
{
// A word counts only at the start of a name part (parts split at non-letters and at a lower to upper case step), so
// "ember" does not match "Chamber" while "Doodad_VR_ForgeFire_First" still has "forge" and "fire" ("forgefire" starts
// with "forge"; "fire" starts the camel case part "Fire").
inline bool Has(std::string const& text, char const* const* words)
{
    std::string marked;
    marked.reserve(text.size() * 2);
    char prev = 0;
    for (char c : text)
    {
        bool const letter = std::isalpha(static_cast<unsigned char>(c)) != 0;
        bool const step = letter && std::isupper(static_cast<unsigned char>(c)) && prev && std::islower(static_cast<unsigned char>(prev));
        if (!letter || step)
            marked += ' ';
        if (letter)
            marked += char(std::tolower(static_cast<unsigned char>(c)));
        prev = letter ? c : 0;
    }
    for (; *words; ++words)
        for (size_t at = marked.find(*words); at != std::string::npos; at = marked.find(*words, at + 1))
            if (at == 0 || marked[at - 1] == ' ')
            return true;
    return false;
}

// Names (the object's own and its model's) of effects the client draws on a door-type object: flames, forges, steam, beams.
inline bool NamesAnEffect(std::string const& name)
{
    static char const* const words[] = {"fire", "flame", "fx", "forge", "brazier", "torch", "spout", "steam", "bellows",
                                        "vortex", "beam", "laser", "spark", "smoke", "glow", "ember", "lava", "magma", nullptr};
    return Has(name, words);
}

// Names of things that do stand in a way: doors, gates, walls, portcullises, webs, cages, rubble, rings, fields.
inline bool NamesABarrier(std::string const& name)
{
    static char const* const words[] = {"door", "gate", "wall", "portcullis", "barrier", "cell", "web", "vault", "cage", "bars",
                                        "collision", "rock", "rubble", "boulder", "ward", "field", "entrance", "entry", "exit",
                                        "curtain", "ring", "cave", "landslide", "blocker", "fence", "bridge", nullptr};
    return Has(name, words);
}

// An effect doodad: an effect word in the object's name or its model's name and no barrier word in either. "Fire Wall",
// "Large Firewall Door", "Flame Walls" and "Fire Field" (raid and dungeon barriers) keep blocking; the forge fires do not.
inline bool IsEffectDoodad(std::string const& objectName, std::string const& modelName)
{
    return (NamesAnEffect(objectName) || NamesAnEffect(modelName)) &&
           !(NamesABarrier(objectName) || NamesABarrier(modelName));
}
}  // namespace DoorBarrierPolicy

#endif
