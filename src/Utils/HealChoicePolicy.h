#ifndef AWARE_BOTS_HEAL_CHOICE_POLICY_H
#define AWARE_BOTS_HEAL_CHOICE_POLICY_H

#include <cstddef>
#include <cstdint>

// Test runs of 2026-11-30 (Slave Pens and Underbog at level 60): paladins spent Flash of Light (37.8 percent of
// base mana, 332 of an 880 pool) on members who were 9 to 12 percent short (13:02:06 and 13:04:44 in the Slave Pens run: 496
// and 655 health landed from a heal of 5729 and 10758), and out of combat on members at 51 percent right after a revive.
// Holy Light costs 12.6 percent and Holy Shock 8, so one Flash of Light was three Holy Lights of mana. Each healing class
// has the same shape of choice (a cheap slow heal, an expensive fast one), only the numbers differ.
//
// The party heal chains of the class strategies pick a spell by the band the member's health is in. This policy runs when
// the chosen heal is about to be cast and may swap it for a cheaper one that does the job. The game side builds the
// options (what the bot can cast now and what each would heal, from the core's own spell numbers); this header has no game
// types so that tests/ can run it.
//
// Rules (tier: core, they hold for every skill level):
//  - A member under the critical threshold in a fight keeps whatever the chain chose: speed beats mana when a death is near.
//  - Out of combat the cheapest option that covers the missing health wins at any mana (time is free, mana goes to the
//    drink that follows).
//  - In a fight under the cheap-heal mana the cheapest option that covers the missing health wins.
//  - In a fight with mana to spare the chosen heal stays unless it would waste most of itself: more than twice the missing
//    health while a cheaper option covers it.
// An option "covers" when it restores at least a share of the missing health (or all of it). When none covers, the option
// with the most health per mana wins (a small heal now and another one next beat a big heal the mana cannot pay twice).
// A swap only ever goes to a cheaper spell.
namespace HealChoicePolicy
{
// Under this mana percentage a fight heal is the cheapest one that covers (the shared save-mana rule starts at 60).
constexpr std::uint32_t CHEAP_HEAL_MANA_PCT = 40;
// An option covers a deficit when it restores at least this share of it.
constexpr std::uint32_t COVER_SHARE_PCT = 60;
// With mana to spare a heal of more than this share of the missing health (200 = twice) counts as wasteful.
constexpr std::uint32_t WASTE_SHARE_PCT = 200;
// The class tables below hold at most this many direct heals; the game side builds one option per spell.
constexpr std::size_t MAX_OPTIONS = 6;

// One spell the bot could cast now. `costTenths` is the cost in tenths of a percent of base mana (126 is 12.6 percent),
// `heal` what it would restore on this target in health points, `castMs` its cast time (0 for an instant).
struct Option
{
    std::uint32_t spellId;
    std::uint32_t costTenths;
    std::uint32_t heal;
    std::uint32_t castMs;
};

// What the healer knows about the member and itself when the cast is about to start.
struct Situation
{
    std::uint32_t missingHealth;  // maximum health minus current health, in health points
    std::uint32_t healthPct;
    std::uint32_t criticalPct;
    std::uint32_t manaPct;
    bool inCombat;
};

enum class Mode
{
    Keep,        // the chain's choice stands
    WasteGuard,  // the chain's choice stands unless it wastes most of itself
    Cheapest     // the cheapest option that covers wins
};

constexpr Mode ModeFor(Situation const& situation)
{
    if (!situation.missingHealth)
        return Mode::Keep;
    if (!situation.inCombat)
        return Mode::Cheapest;
    if (situation.healthPct < situation.criticalPct)
        return Mode::Keep;
    return situation.manaPct < CHEAP_HEAL_MANA_PCT ? Mode::Cheapest : Mode::WasteGuard;
}

constexpr std::uint32_t Effective(Option const& option, std::uint32_t missingHealth)
{
    return option.heal < missingHealth ? option.heal : missingHealth;
}

constexpr bool Covers(Option const& option, std::uint32_t missingHealth)
{
    return std::uint64_t(Effective(option, missingHealth)) * 100 >= std::uint64_t(missingHealth) * COVER_SHARE_PCT;
}

// True when `a` is the better pick of two options for this deficit. Both cover, or neither does.
constexpr bool Better(Option const& a, Option const& b, std::uint32_t missingHealth)
{
    bool const aCovers = Covers(a, missingHealth);
    bool const bCovers = Covers(b, missingHealth);
    if (aCovers != bCovers)
        return aCovers;

    std::uint32_t const aEffective = Effective(a, missingHealth);
    std::uint32_t const bEffective = Effective(b, missingHealth);
    if (aCovers)
    {
        // Cheapest first; for the same cost the bigger heal, then the faster cast.
        if (a.costTenths != b.costTenths)
            return a.costTenths < b.costTenths;
        if (aEffective != bEffective)
            return aEffective > bEffective;
        return a.castMs < b.castMs;
    }

    // Neither covers: the most health per mana (cross-multiplied, so no division), then the cheaper.
    std::uint64_t const aPerMana = std::uint64_t(aEffective) * b.costTenths;
    std::uint64_t const bPerMana = std::uint64_t(bEffective) * a.costTenths;
    if (aPerMana != bPerMana)
        return aPerMana > bPerMana;
    return a.costTenths < b.costTenths;
}

// Index of the best option for this deficit, or -1 when the list is empty. An option without a cost or a heal is skipped.
inline int Best(Option const* options, std::size_t count, std::uint32_t missingHealth)
{
    int best = -1;
    for (std::size_t i = 0; i < count; ++i)
    {
        if (!options[i].costTenths || !options[i].heal)
            continue;
        if (best < 0 || Better(options[i], options[std::size_t(best)], missingHealth))
            best = int(i);
    }
    return best;
}

constexpr bool Wasteful(Option const& option, std::uint32_t missingHealth)
{
    return std::uint64_t(option.heal) * 100 > std::uint64_t(missingHealth) * WASTE_SHARE_PCT;
}

// The spell to cast: `plannedSpellId` (what the chain chose) or a cheaper one from `options`. A planned spell that is not in
// the list (a heal over time, an instant with its own rule, a big area heal) is never swapped.
inline std::uint32_t Choose(Option const* options, std::size_t count, std::uint32_t plannedSpellId, Situation const& situation)
{
    Mode const mode = ModeFor(situation);
    if (mode == Mode::Keep)
        return plannedSpellId;

    Option const* planned = nullptr;
    for (std::size_t i = 0; i < count; ++i)
        if (options[i].spellId == plannedSpellId)
            planned = &options[i];
    if (!planned || !planned->costTenths)
        return plannedSpellId;
    if (mode == Mode::WasteGuard && !Wasteful(*planned, situation.missingHealth))
        return plannedSpellId;

    int const best = Best(options, count, situation.missingHealth);
    if (best < 0 || options[std::size_t(best)].costTenths >= planned->costTenths)
        return plannedSpellId;
    return options[std::size_t(best)].spellId;
}

// Cost of the direct heals of each healing class, in tenths of a percent of base mana (SpellPower.dbc, the same numbers the
// class sheets quote). Heals over time, absorbs, area heals and the Holy Power heals have their own rules and are not listed.
// The monk has one direct heal (Surging Mist) and so nothing to choose between.
struct SpellCost
{
    std::uint32_t spellId;
    std::uint32_t costTenths;
};

constexpr std::uint8_t CLASS_PALADIN = 2;
constexpr std::uint8_t CLASS_PRIEST = 5;
constexpr std::uint8_t CLASS_SHAMAN = 7;
constexpr std::uint8_t CLASS_DRUID = 11;

// Holy Shock 8.0, Holy Light 12.6, Divine Light 36.0, Flash of Light 37.8. A Retribution or Protection paladin knows only
// Flash of Light of these, so the list never offers it a cheaper one.
// Selfless Healer (stacks aura 114250) takes this share off the cost of the next Flash of Light per stack; three stacks make
// it free, and a free cast is never swapped for a cheaper one that still costs mana (class sheet, Retribution paladin).
constexpr std::uint32_t FLASH_OF_LIGHT = 19750;
constexpr std::uint32_t SELFLESS_HEALER_STACKS_AURA = 114250;
constexpr std::uint32_t SELFLESS_HEALER_SHARE_PER_STACK = 35;
constexpr std::uint32_t FlashOfLightCost(std::uint32_t costTenths, std::uint32_t stacks)
{
    std::uint32_t const off = stacks * SELFLESS_HEALER_SHARE_PER_STACK;
    return off >= 100 ? 0 : costTenths * (100 - off) / 100;
}

// With Nature's Swiftness up the druid's Healing Touch is the instant emergency heal the strategy asked for (BT-123); a
// slower cheap heal in its place would waste the cooldown.
constexpr std::uint32_t NATURES_SWIFTNESS_AURA = 132158;

constexpr SpellCost PALADIN_HEALS[] = { { 20473, 80 }, { 635, 126 }, { 82326, 360 }, { FLASH_OF_LIGHT, 378 } };
// Heal 1.9, Flash Heal 5.9, Greater Heal 5.9.
constexpr SpellCost PRIEST_HEALS[] = { { 2050, 19 }, { 2061, 59 }, { 2060, 59 } };
// Healing Wave 9.9, Greater Healing Wave 26.9, Healing Surge 34.3.
constexpr SpellCost SHAMAN_HEALS[] = { { 331, 99 }, { 77472, 269 }, { 8004, 343 } };
// Nourish 10.2, Healing Touch 28.9, Regrowth 29.7.
constexpr SpellCost DRUID_HEALS[] = { { 50464, 102 }, { 5185, 289 }, { 8936, 297 } };

// The direct heals of a class and how many there are (0 for a class with nothing to choose between).
inline SpellCost const* HealsOf(std::uint8_t classId, std::size_t& count)
{
    switch (classId)
    {
        case CLASS_PALADIN:
            count = sizeof(PALADIN_HEALS) / sizeof(PALADIN_HEALS[0]);
            return PALADIN_HEALS;
        case CLASS_PRIEST:
            count = sizeof(PRIEST_HEALS) / sizeof(PRIEST_HEALS[0]);
            return PRIEST_HEALS;
        case CLASS_SHAMAN:
            count = sizeof(SHAMAN_HEALS) / sizeof(SHAMAN_HEALS[0]);
            return SHAMAN_HEALS;
        case CLASS_DRUID:
            count = sizeof(DRUID_HEALS) / sizeof(DRUID_HEALS[0]);
            return DRUID_HEALS;
        default:
            count = 0;
            return nullptr;
    }
}
}  // namespace HealChoicePolicy

#endif
