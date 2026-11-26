#pragma once

#include "CrowdControlDutyPolicy.h"
#include <cstdint>

namespace CrowdControlMarkPolicy
{
constexpr float PACK_RADIUS = 12.0f;
constexpr unsigned CC_WAIT_SECONDS = 3;
constexpr unsigned MAX_CONTROLS = 2;

enum class Type { Beast, Dragonkin, Demon, Giant, Humanoid, Undead, Other };
constexpr bool TypeFits(CrowdControlDutyPolicy::Spell spell, Type type, bool inCombat)
{
    using CrowdControlDutyPolicy::Spell;
    switch (spell)
    {
        case Spell::Sap: return !inCombat && (type == Type::Humanoid || type == Type::Beast || type == Type::Demon);
        case Spell::ShackleUndead: return type == Type::Undead;
        case Spell::Hibernate: return type == Type::Beast || type == Type::Dragonkin;
        case Spell::Polymorph: case Spell::Hex: return type == Type::Humanoid || type == Type::Beast;
        case Spell::Repentance: return type == Type::Humanoid || type == Type::Demon || type == Type::Dragonkin || type == Type::Giant || type == Type::Undead;
        case Spell::Cyclone: return type != Type::Beast && type != Type::Dragonkin;
        case Spell::FreezingTrap: return true;
        default: return false;
    }
}
constexpr bool PackEligible(unsigned count) { return count >= 4; }
constexpr bool CanAdd(unsigned count) { return count < MAX_CONTROLS; }
struct Pick
{
    std::uint64_t guid = 0;
    float distance = 0;
    void Add(std::uint64_t candidate, float candidateDistance, bool eligible)
    {
        if (eligible && candidate && (!guid || candidateDistance > distance || (candidateDistance == distance && candidate < guid)))
        { guid = candidate; distance = candidateDistance; }
    }
};
struct State
{
    std::uint64_t skull = 0;
    std::uint64_t group = 0;
    std::uint64_t mobs[MAX_CONTROLS] = {};
    unsigned icons[MAX_CONTROLS] = {};
    unsigned count = 0;
    long started = 0;
    bool combat = false;
};
}
