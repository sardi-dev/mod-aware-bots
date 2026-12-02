/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * BT-883: the healer's step into sight, free of game types so that tests/ can run it.
 *
 * Temple of the Jade Serpent proof run of 2026-12-02 (Wise Mari): a Holy paladin logged "cannot heal Otherion at 37
 * percent: no line of sight (28 to 56.8 yd)" for five minutes and never moved. The walk BT-175 gave her goes to the
 * member's own position, which on a rim reached by another route is no path or a long one, and it said nothing when it
 * failed. A player healer looks for a place from where she sees the hurt member and, if she can, the tank, walks there
 * and heals. This is that choice: when to step (health and time unseen, by skill tier), which member first, which spot,
 * how often to search, and when to give up.
 */

#ifndef AWARE_BOTS_HEALER_SIGHT_POLICY_H
#define AWARE_BOTS_HEALER_SIGHT_POLICY_H

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "PullSightPolicy.h"

namespace HealerSightPolicy
{
// ---- when to step ---------------------------------------------------------------------------------------------------
// A member under these health percentages that the healer cannot heal (no sight, or beyond heal range) for UNSEEN_MS is
// worth a step. Core: the dying member (the BT-175 line, 60 percent for 5 s, now 3 s). Good: a member under three
// quarters and the tank under nine tenths. Expert: a member under nine tenths and the tank at any loss.
constexpr std::uint32_t MEMBER_CORE_PCT = 60;
constexpr std::uint32_t MEMBER_GOOD_PCT = 75;
constexpr std::uint32_t MEMBER_EXPERT_PCT = 90;
constexpr std::uint32_t TANK_CORE_PCT = 75;
constexpr std::uint32_t TANK_GOOD_PCT = 90;
constexpr std::uint32_t TANK_EXPERT_PCT = 100;
// "A few seconds": a member who steps behind a pillar for a moment is not chased.
constexpr std::uint32_t UNSEEN_MS = 3000;
// With this mana or less the healer cannot cast anyway (HealerGuardrails::NoHealReason); a walk heals nobody.
constexpr std::uint32_t NO_MANA_PCT = 5;

constexpr std::uint32_t ThresholdPct(bool isTank, bool usesGood, bool usesExpert)
{
    return isTank ? (usesExpert ? TANK_EXPERT_PCT : usesGood ? TANK_GOOD_PCT : TANK_CORE_PCT)
                  : (usesExpert ? MEMBER_EXPERT_PCT : usesGood ? MEMBER_GOOD_PCT : MEMBER_CORE_PCT);
}

// Whether a member counts as unseen (the healer cannot heal him now). In a fight (hers) sight and range both count. Out of a
// fight only a member who is fighting and out of her sight does: a hurt member beside the group after a pull is the follow
// code's walk, not a search every few seconds.
constexpr bool CountsAsUnseen(bool healerInCombat, bool memberInCombat, bool inSight, bool inRange)
{
    return healerInCombat ? (!inSight || !inRange) : (memberInCombat && !inSight);
}

// What the healer knows of one member.
struct Facts
{
    std::uint64_t id = 0;
    std::uint32_t healthPct = 100;
    bool isTank = false;
    std::uint32_t unseenMs = 0;  // how long out of sight or out of heal range; 0 when she can heal him now
};

// The member to step to: the tank first when he qualifies, else the one with the lowest health. -1 when none qualifies.
inline int Choose(Facts const* facts, std::size_t count, bool usesGood, bool usesExpert)
{
    int best = -1;
    for (std::size_t i = 0; i < count; ++i)
    {
        Facts const& f = facts[i];
        if (f.unseenMs < UNSEEN_MS || f.healthPct >= ThresholdPct(f.isTank, usesGood, usesExpert))
            continue;
        if (best < 0)
        {
            best = int(i);
            continue;
        }
        Facts const& b = facts[best];
        if ((f.isTank && !b.isTank) || (f.isTank == b.isTank && f.healthPct < b.healthPct))
            best = int(i);
    }
    return best;
}

// Since when each member has been unseen. Eight slots (a dungeon group is five); the slot not read the longest is reused.
class UnseenTracker
{
public:
    static constexpr std::size_t CAPACITY = 8;

    // Call for each member read, with whether she cannot heal him now. Returns the milliseconds he has been unseen.
    std::uint32_t Update(std::uint64_t id, bool unseen, std::uint32_t nowMs)
    {
        Entry* entry = Find(id);
        if (!entry)
        {
            if (!unseen)
                return 0;
            entry = Claim();
            *entry = Entry{ id, nowMs, nowMs, true };
        }
        entry->lastReadMs = nowMs;
        if (!unseen)
        {
            entry->sinceMs = 0;
            return 0;
        }
        if (!entry->sinceMs)
            entry->sinceMs = nowMs ? nowMs : 1;
        return nowMs - entry->sinceMs;
    }

private:
    struct Entry
    {
        std::uint64_t id = 0;
        std::uint32_t sinceMs = 0;
        std::uint32_t lastReadMs = 0;
        bool used = false;
    };

    Entry* Find(std::uint64_t id)
    {
        for (Entry& entry : m_entries)
            if (entry.used && entry.id == id)
                return &entry;
        return nullptr;
    }

    Entry* Claim()
    {
        Entry* oldest = &m_entries[0];
        for (Entry& entry : m_entries)
        {
            if (!entry.used)
                return &entry;
            if (entry.lastReadMs < oldest->lastReadMs)
                oldest = &entry;
        }
        return oldest;
    }

    Entry m_entries[CAPACITY];
};

// ---- the spot -------------------------------------------------------------------------------------------------------
// Candidate spots lie on rings round the member (the same 12 angles as every sight search, PullSightPolicy.h), at these
// shares of the heal reach, never farther than the 40 yards of a healing spell.
constexpr float SPOT_RANGE_CAP_YARDS = 40.0f;
constexpr float RING_SHARES[] = { 0.4f, 0.7f, 0.95f };
constexpr unsigned RINGS = sizeof(RING_SHARES) / sizeof(RING_SHARES[0]);
constexpr unsigned SPOT_COUNT = RINGS * PullSightPolicy::SPOTS_PER_RING;
// A healer heals from below a rim or above a pit, so the floor test is wider than the pull's 3 yards.
constexpr float SPOT_MAX_DZ = 8.0f;
// A candidate spot must clear a live hazard by this margin (the same as MopTjs::SAFE_CLEARANCE).
constexpr float HAZARD_MARGIN_YARDS = 2.0f;

constexpr float RingYards(float healReach, unsigned ring)
{
    float const reach = healReach < SPOT_RANGE_CAP_YARDS ? healReach : SPOT_RANGE_CAP_YARDS;
    return reach * RING_SHARES[ring % RINGS];
}

constexpr bool SpotFloorOk(float spotZ, float memberZ) { return std::fabs(spotZ - memberZ) <= SPOT_MAX_DZ; }

struct Spot
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float fromBot = 0.0f;       // straight distance from the healer now
    bool seesMember = false;
    bool seesTank = false;      // true also when there is no other tank to see (the member is the tank, or none is known)
    bool inHazard = false;
};

// Usable spots by rank, best first: a spot that sees the member and the tank, then one that sees the member only; inside
// each rank the nearest to the healer first. A spot without sight of the member or inside a hazard is dropped. `out` holds
// at least `count` indexes; returns how many were written.
inline std::size_t Order(Spot const* spots, std::size_t count, std::size_t* out)
{
    std::size_t kept = 0;
    for (std::size_t i = 0; i < count; ++i)
    {
        if (!spots[i].seesMember || spots[i].inHazard)
            continue;
        std::size_t at = kept;
        while (at > 0)
        {
            Spot const& other = spots[out[at - 1]];
            bool const before = (spots[i].seesTank && !other.seesTank) ||
                                (spots[i].seesTank == other.seesTank && spots[i].fromBot < other.fromBot);
            if (!before)
                break;
            --at;
        }
        for (std::size_t j = kept; j > at; --j)
            out[j] = out[j - 1];
        out[at] = i;
        ++kept;
    }
    return kept;
}

// The best few spots by this order get a path search; one search costs at most this many.
constexpr unsigned PATH_SEARCHES = 4;
// The walk to a spot: a complete path, not longer than this many times the straight line (plus slack) and never longer
// than the cap. Longer than the pull's detour (a dying member is worth a detour), shorter than a lap round the room.
constexpr float MAX_DETOUR_FACTOR = 3.0f;
constexpr float DETOUR_SLACK_YARDS = 20.0f;
constexpr float MAX_WALK_YARDS = 90.0f;
constexpr bool PathAcceptable(bool complete, float pathLength, float straight)
{
    return complete && pathLength <= MAX_WALK_YARDS && pathLength <= MAX_DETOUR_FACTOR * straight + DETOUR_SLACK_YARDS;
}

// ---- pace -----------------------------------------------------------------------------------------------------------
// A search (rings, sight tests, path searches) at most this often per healer.
constexpr std::uint32_t SEARCH_GAP_MS = 4000;
// A walk that was launched is left alone for this long while the healer still moves.
constexpr std::uint32_t WALK_HOLD_MS = 8000;
// A refused walk (no spot, no path, a closed door) stops the step for this long (the BT-858 refusal window).
constexpr std::uint32_t GIVE_UP_MS = 20000;
// The "steps into sight" line, at most this often per healer.
constexpr std::uint32_t LOG_GAP_MS = 10000;
// Steps for one member without ever seeing him before the healer stops chasing him (he runs, or it is no route).
constexpr unsigned MAX_STEPS_PER_MEMBER = 5;

// Millisecond clocks wrap and 0 means "never".
constexpr bool Elapsed(std::uint32_t sinceMs, std::uint32_t nowMs, std::uint32_t gapMs)
{
    return sinceMs == 0 || std::uint32_t(nowMs - sinceMs) >= gapMs;
}
constexpr bool MaySearch(std::uint32_t lastSearchMs, std::uint32_t nowMs) { return Elapsed(lastSearchMs, nowMs, SEARCH_GAP_MS); }
constexpr bool LogDue(std::uint32_t lastLogMs, std::uint32_t nowMs) { return Elapsed(lastLogMs, nowMs, LOG_GAP_MS); }
constexpr bool GivenUp(std::uint32_t giveUpAtMs, std::uint32_t nowMs) { return giveUpAtMs != 0 && !Elapsed(giveUpAtMs, nowMs, GIVE_UP_MS); }
constexpr bool WalkInFlight(std::uint32_t startedMs, std::uint32_t nowMs, bool moving)
{
    return moving && startedMs != 0 && !Elapsed(startedMs, nowMs, WALK_HOLD_MS);
}

// What the step remembers between ticks (one per bot, kept in PlayerbotAI).
struct State
{
    UnseenTracker unseen;
    std::uint32_t lastSearchMs = 0;
    std::uint32_t giveUpAtMs = 0;   // when the step gave up (0: it has not)
    std::uint32_t lastLogMs = 0;
    std::uint32_t walkStartedMs = 0;
    std::uint64_t memberId = 0;     // the member the steps were for
    // The member the value "healer sight member" picked, by guid: the action finds him again on its own map (the value is
    // cached for a second, in which a member can log out or change map).
    std::uint64_t pickedGuid = 0;
    unsigned steps = 0;             // searches for him since he was last seen

    // A search for this member begins: true while the count of searches is within the limit.
    bool NoteStep(std::uint64_t id)
    {
        if (id != memberId)
        {
            memberId = id;
            steps = 0;
        }
        return ++steps <= MAX_STEPS_PER_MEMBER;
    }
    void Seen() { steps = 0; memberId = 0; }
    void GiveUp(std::uint32_t nowMs) { giveUpAtMs = nowMs ? nowMs : 1; steps = 0; pickedGuid = 0; }
};
}  // namespace HealerSightPolicy

#endif
