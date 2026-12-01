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
inline bool Has(std::string const& text, char const* const* words)
{
    std::string lower;
    lower.reserve(text.size());
    for (char c : text)
        lower += char(std::tolower(static_cast<unsigned char>(c)));
    for (; *words; ++words)
        if (lower.find(*words) != std::string::npos)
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
