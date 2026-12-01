#pragma once

#include "CrowdControlDutyPolicy.h"
#include <cmath>
#include <cstdint>

namespace CrowdControlMarkPolicy
{
constexpr float PACK_RADIUS = 12.0f;
// Underbog proof run, 2026-11-30: three seconds ended before a mage out of cast range had walked in and cast; the wait
// ends as soon as every awaited control is set, so the larger cap only costs time when a controller cannot reach.
constexpr unsigned CC_WAIT_SECONDS = 8;
constexpr unsigned MAX_CONTROLS = 2;
// The skull and two more hostiles are a pack worth controlling: one control leaves the tank two to hold.
constexpr unsigned MIN_PACK = 3;
// After the last uncontrolled attacker is dead the group kills the controlled mobs: the marks go after this long.
constexpr long RELEASE_SECONDS = 2;
// Icons a human leads with: star to square. The cross is the kill order's second mark and the skull the pull, so a human
// who set only those still gets the tank's control marks (BT-715).
constexpr unsigned LAST_HUMAN_ICON = 5;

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
constexpr bool PackEligible(unsigned count) { return count >= MIN_PACK; }
// How many controls a pack of this size gets: at least two mobs stay for the tank.
constexpr unsigned ControlsWanted(unsigned pack)
{
    return pack < MIN_PACK ? 0 : (pack - 2 < MAX_CONTROLS ? pack - 2 : MAX_CONTROLS);
}
constexpr bool CanAdd(unsigned count, unsigned pack) { return count < ControlsWanted(pack); }
// A human in the group who marked anything from star to square has made the control plan.
constexpr bool LeftToHuman(bool humanInGroup, bool humanIconMarked) { return humanInGroup && humanIconMarked; }
// The tank waits for the controls it asked for: until all are set or the cap is reached. A control that cannot be seen
// on the mob before the fight (a trap lies where the hunter stands) is not awaited.
constexpr bool WaitsForControls(unsigned awaited, unsigned set, long elapsedSeconds)
{
    return awaited > set && elapsedSeconds < long(CC_WAIT_SECONDS);
}
// A controller inside the distance of its spell but without sight of the mark (a castle corridor, a pillar) can neither
// cast nor walk: the reach action sees it "in range" and stays put. Utgarde Keep proof run of 2026-12-01: the mage and the
// hunter cast nothing in the 24 s between the marks and the pull. Without sight the walk asks for a distance a few yards
// closer than now, never closer than the standoff (the pack's aggro radius is about 20 yd) and never farther than normal.
constexpr float LOS_STEP_YARDS = 6.0f;
constexpr float LOS_STANDOFF_YARDS = 12.0f;
constexpr float ApproachFor(float standard, float distanceNow, bool inSight)
{
    if (inSight)
        return standard;
    float const closer = distanceNow - LOS_STEP_YARDS;
    float const floored = closer > LOS_STANDOFF_YARDS ? closer : LOS_STANDOFF_YARDS;
    return floored < standard ? floored : standard;
}
// A mark counts toward the wait unless it cannot show on the mob before the fight: a trap laid at the hunter's feet. A
// launched trap lands on the mob and freezes it at once, so it is awaited when its controller has a launcher (BT-796).
constexpr bool AwaitsControl(bool trapMark, bool controllerLaunches) { return !trapMark || controllerLaunches; }
// At the cap a control that has not landed is dropped: the marked mob would join the pull while the tank and the damage
// dealers leave it alone (the moon is a kill exclusion), and a late cast in the fight only costs the group more.
constexpr bool DropUnsetAtCap(unsigned awaited, unsigned set, long elapsedSeconds)
{
    return awaited > set && elapsedSeconds >= long(CC_WAIT_SECONDS);
}
// Once the fight is on and every attacker that is not under control is gone, the controlled mobs become kill targets.
constexpr bool ReleaseDue(bool fightStarted, bool skullGone, unsigned uncontrolledAttackers, unsigned controlsAlive,
                          long clearSince, long now)
{
    return fightStarted && skullGone && uncontrolledAttackers == 0 && controlsAlive > 0 && clearSince > 0 &&
           now - clearSince >= RELEASE_SECONDS;
}
// Where the pack stands: the mean of its members that stand still. A creature on a waypoint path or walking is not part of
// it (BT-798: the Underbog pull of 2026-12-01 marked a patrolling bat 12 yd from the skull for the mage, and it flew out of
// range).
class Centre
{
public:
    void Add(float x, float y) { sumX += x; sumY += y; ++count; }
    unsigned Count() const { return count; }
    float Distance(float x, float y) const
    {
        if (!count)
            return 0.0f;
        float const dx = x - sumX / float(count);
        float const dy = y - sumY / float(count);
        return std::sqrt(dx * dx + dy * dy);
    }

private:
    float sumX = 0.0f;
    float sumY = 0.0f;
    unsigned count = 0;
};
// The control goes on a mob that stays: not one that walks. A creature that casts or heals comes first (it does the most
// harm free, and a controlled caster cannot cast); among equals the one nearest the pack centre, which stays within reach
// of the controller longest, then the lower guid.
struct Pick
{
    std::uint64_t guid = 0;
    float distance = 0; // from the pack centre
    bool caster = false;
    void Add(std::uint64_t candidate, float candidateDistance, bool eligible, bool candidateCaster = false,
             bool walks = false)
    {
        if (!eligible || walks || !candidate)
            return;
        bool const better = !guid || (candidateCaster != caster ? candidateCaster :
            (candidateDistance < distance || (candidateDistance == distance && candidate < guid)));
        if (better)
        { guid = candidate; distance = candidateDistance; caster = candidateCaster; }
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
    long clearSince = 0; // since when no uncontrolled attacker stands (0 while one does)
    bool combat = false;
};
}
