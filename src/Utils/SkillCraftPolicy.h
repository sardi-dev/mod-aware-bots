/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_SKILL_CRAFT_POLICY_H
#define AWARE_BOTS_SKILL_CRAFT_POLICY_H

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

// BT-776 (ADR 0016 and 0017): a random bot raises its crafting and secondary skills like a player does, by making things
// it knows the recipe of, from reagents it already carries, standing where the recipe can be made (a cooking fire, an
// anvil, a forge, or anywhere). Nothing is handed out: the core takes the reagents and gives the skill point through its
// own craft rules (Player::UpdateCraftSkill). These are the pure rules: which recipe is worth making, when a bot goes to
// craft, and how long a visit lasts. The wiring (recipe index, reagent counts, the cast) is BotCrafting.
namespace SkillCraftPolicy
{
// The colour a recipe has at a skill value, as the core derives the skill-up chance from it (Player::UpdateCraftSkill:
// grey at the recipe's high value, green halfway, yellow from its low value, orange below).
enum class Color : uint8_t
{
    Grey = 0,
    Green,
    Yellow,
    Orange
};

constexpr Color ColorOf(uint32_t skillValue, uint32_t yellowFrom, uint32_t greyFrom)
{
    if (skillValue >= greyFrom)
        return Color::Grey;
    if (skillValue >= (greyFrom + yellowFrom) / 2)
        return Color::Green;
    if (skillValue >= yellowFrom)
        return Color::Yellow;
    return Color::Orange;
}

// What a recipe is worth for a skill point: the world's default chances (orange 100, yellow 75, green 25, grey 0).
constexpr uint32_t ChancePercent(Color color)
{
    switch (color)
    {
        case Color::Orange: return 100;
        case Color::Yellow: return 75;
        case Color::Green: return 25;
        case Color::Grey: break;
    }
    return 0;
}

// One recipe the bot knows, with what the caller measured: the bot's own skill value and cap in the recipe's skill, the
// reagents it carries, the tools it has. `focus` is the spell focus the recipe needs near the bot (1 anvil, 3 forge,
// 4 cooking fire), 0 for none.
struct Candidate
{
    uint32_t spell = 0;
    uint32_t skill = 0;
    uint32_t skillValue = 0;
    uint32_t skillMax = 0;
    uint32_t required = 0;
    uint32_t yellowFrom = 0;
    uint32_t greyFrom = 0;
    uint32_t focus = 0;
    uint32_t reagentUnits = 0;
    bool reagentsOwned = false;
    bool toolsOwned = false;
};

// A recipe can still give a skill point: the bot has the skill value it asks, the skill is below its cap and the
// recipe is not grey, and the bot carries its reagents and tools.
constexpr bool GivesSkill(Candidate const& c)
{
    return c.spell && c.skill && c.skillValue >= c.required && c.skillValue < c.skillMax && c.greyFrom &&
           ColorOf(c.skillValue, c.yellowFrom, c.greyFrom) != Color::Grey && c.reagentsOwned && c.toolsOwned;
}

// A station is a spell focus id of the client data (SpellFocusObject.dbc); the ids are small, so a mask holds them.
constexpr uint32_t StationBit(uint32_t focus) { return focus && focus < 32 ? (1u << focus) : 0; }

struct Pick
{
    bool found = false;
    size_t index = 0;
    Color color = Color::Grey;
};

// The recipe to make next: the surest skill point first (orange, yellow, green), then the one that uses the fewest
// reagents, then the lower skill value (the skill that lags), then the lower spell id so the choice is stable.
// `stationsHere` is a mask of the stations within the bot's reach (StationBit): only recipes that need no station, or
// one of those, count. `anyStation` ignores stations, to plan an errand to the station.
inline Pick Choose(std::vector<Candidate> const& candidates, uint32_t stationsHere, bool anyStation)
{
    Pick best;
    for (size_t i = 0; i < candidates.size(); ++i)
    {
        Candidate const& c = candidates[i];
        if (!GivesSkill(c))
            continue;
        if (!anyStation && c.focus && !(stationsHere & StationBit(c.focus)))
            continue;

        Color const color = ColorOf(c.skillValue, c.yellowFrom, c.greyFrom);
        if (best.found)
        {
            Candidate const& b = candidates[best.index];
            if (ChancePercent(color) != ChancePercent(best.color))
            {
                if (ChancePercent(color) < ChancePercent(best.color))
                    continue;
            }
            else if (c.reagentUnits != b.reagentUnits)
            {
                if (c.reagentUnits > b.reagentUnits)
                    continue;
            }
            else if (c.skillValue != b.skillValue)
            {
                if (c.skillValue > b.skillValue)
                    continue;
            }
            else if (c.spell >= b.spell)
                continue;
        }
        best.found = true;
        best.index = i;
        best.color = color;
    }
    return best;
}

// The stations a visit could go to, best first: the distinct `focus` values (0 for a recipe that needs none) of the recipes that
// give a skill point, ordered by the surest point they offer, then by the fewest reagents, then by the focus id. A town
// with no station for the first still has a place for the next.
inline std::vector<uint32_t> OrderedFoci(std::vector<Candidate> const& candidates)
{
    struct Entry
    {
        uint32_t focus;
        uint32_t chance;
        uint32_t reagents;
    };
    std::vector<Entry> entries;
    for (Candidate const& c : candidates)
    {
        if (!GivesSkill(c))
            continue;
        uint32_t const chance = ChancePercent(ColorOf(c.skillValue, c.yellowFrom, c.greyFrom));
        bool found = false;
        for (Entry& e : entries)
            if (e.focus == c.focus)
            {
                found = true;
                if (chance > e.chance || (chance == e.chance && c.reagentUnits < e.reagents))
                {
                    e.chance = chance;
                    e.reagents = c.reagentUnits;
                }
            }
        if (!found)
            entries.push_back({ c.focus, chance, c.reagentUnits });
    }

    // Insertion sort: a bot has a handful of foci.
    for (size_t i = 1; i < entries.size(); ++i)
        for (size_t j = i; j > 0; --j)
        {
            Entry const& a = entries[j - 1];
            Entry const& b = entries[j];
            bool const swap = b.chance != a.chance ? b.chance > a.chance
                            : b.reagents != a.reagents ? b.reagents < a.reagents
                            : b.focus < a.focus;
            if (!swap)
                break;
            std::swap(entries[j - 1], entries[j]);
        }

    std::vector<uint32_t> foci;
    for (Entry const& e : entries)
        foci.push_back(e.focus);
    return foci;
}

// Visits ----------------------------------------------------------------------------------------------------------

// A bot visits a station (or a corner of town for a recipe that needs none) to craft at most this often; after a visit
// that made nothing it waits longer. Bots walk and craft in town only, so the cost stays a town errand's.
constexpr uint32_t VISIT_GAP_MIN_MS = 8 * 60 * 1000;
constexpr uint32_t VISIT_GAP_MAX_MS = 15 * 60 * 1000;
constexpr uint32_t EMPTY_VISIT_GAP_MS = 30 * 60 * 1000;
// A bot that chose the visit and never reached its spot tries again after this.
constexpr uint32_t RETRY_GAP_MS = 3 * 60 * 1000;

// roll: any number in [0, 100).
constexpr uint32_t VisitGapMs(uint32_t roll)
{
    return VISIT_GAP_MIN_MS + (VISIT_GAP_MAX_MS - VISIT_GAP_MIN_MS) * (roll % 100) / 99;
}

constexpr uint32_t ElapsedMs(uint32_t sinceMs, uint32_t nowMs) { return nowMs - sinceMs; }

// Whether the bot may plan a crafting visit now: it never did, or the gap since the end of the last one has passed.
constexpr bool VisitDue(bool visitedBefore, uint32_t lastEndMs, uint32_t gapMs, uint32_t nowMs)
{
    return !visitedBefore || ElapsedMs(lastEndMs, nowMs) >= gapMs;
}

// A visit lasts while the bot still makes things, within these bounds: the cast count keeps one bot from emptying its
// bags in one go, the time keeps it from holding a station for good.
constexpr uint32_t VISIT_MAX_CASTS = 30;
constexpr uint32_t VISIT_MAX_MS = 150 * 1000;
constexpr uint32_t VISIT_MAX_FAILED_CASTS = 3;

// A visit that casts nothing for this long (no recipe left, the station out of reach) is over.
constexpr uint32_t VISIT_IDLE_MS = 10 * 1000;

constexpr bool VisitWorking(uint32_t casts, uint32_t failedCasts, uint32_t startedMs, uint32_t lastCastMs, uint32_t nowMs);

constexpr bool VisitMayContinue(uint32_t casts, uint32_t failedCasts, uint32_t startedMs, uint32_t nowMs)
{
    return casts < VISIT_MAX_CASTS && failedCasts < VISIT_MAX_FAILED_CASTS &&
           ElapsedMs(startedMs, nowMs) < VISIT_MAX_MS;
}

constexpr bool VisitWorking(uint32_t casts, uint32_t failedCasts, uint32_t startedMs, uint32_t lastCastMs, uint32_t nowMs)
{
    return VisitMayContinue(casts, failedCasts, startedMs, nowMs) && ElapsedMs(lastCastMs, nowMs) < VISIT_IDLE_MS;
}

// The bags must keep room for what is made: no crafting from this fill level on (the same 90 percent the loot pipeline
// refuses new items at is too late for a stack of bandages).
constexpr uint32_t BAG_FULL_PERCENT = 85;
constexpr bool BagsHaveRoom(uint32_t percentUsed) { return percentUsed < BAG_FULL_PERCENT; }

// The kinds of spell a recipe may be: it creates an item from reagents. A recipe that enchants an item, that needs a
// target, or that has a long cooldown (a transmute) is left out of the index.
constexpr uint32_t LONG_COOLDOWN_MS = 60 * 1000;
constexpr bool IsPlainRecipe(bool tradeSpell, bool createsItem, bool enchantsOrTargets, uint32_t cooldownMs,
                             uint32_t reagentKinds)
{
    return tradeSpell && createsItem && !enchantsOrTargets && cooldownMs < LONG_COOLDOWN_MS && reagentKinds > 0;
}

// Spell focus ids of the client data (SpellFocusObject.dbc) that matter here.
constexpr uint32_t FOCUS_NONE = 0;
constexpr uint32_t FOCUS_ANVIL = 1;
constexpr uint32_t FOCUS_FORGE = 3;
constexpr uint32_t FOCUS_COOKING_FIRE = 4;

// A station object stands too close to be used when the core's check (half the object's range) is under this many
// yards: the bot stands 2 yards in front and must still be inside it.
constexpr float MIN_FOCUS_REACH_YARDS = 3.5f;
constexpr bool FocusReachable(uint32_t focusDist) { return float(focusDist) / 2.0f >= MIN_FOCUS_REACH_YARDS; }
}  // namespace SkillCraftPolicy

#endif
