/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "BugSquadRosterPolicy.h"
#include "TestHarness.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
using namespace BugSquadRosterPolicy;

bool HasDash(std::string const& text)
{
    return text.find("\xE2\x80\x93") != std::string::npos || text.find("\xE2\x80\x94") != std::string::npos;
}

std::vector<Slot const*> OnContinent(std::vector<Slot> const& roster, Continent continent)
{
    std::vector<Slot const*> slots;
    for (Slot const& slot : roster)
        if (slot.continent == continent)
            slots.push_back(&slot);
    return slots;
}

bool SameSlot(Slot const& a, Slot const& b)
{
    return a.index == b.index && a.continent == b.continent && a.group == b.group && a.seat == b.seat &&
        a.role == b.role && a.classId == b.classId && a.faction == b.faction && a.race == b.race &&
        a.gender == b.gender && a.level == b.level && a.name == b.name;
}
}  // namespace

TEST(bug_squad_default_roster_has_the_decided_team_sizes)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    CHECK(roster.size() == 20);
    CHECK(OnContinent(roster, Continent::PANDARIA).size() == 5);
    CHECK(OnContinent(roster, Continent::EASTERN_KINGDOMS).size() == 5);
    CHECK(OnContinent(roster, Continent::KALIMDOR).size() == 5);
    CHECK(OnContinent(roster, Continent::NORTHREND).size() == 3);
    CHECK(OnContinent(roster, Continent::OUTLAND).size() == 2);
    for (std::uint32_t i = 0; i < roster.size(); ++i)
        CHECK(roster[i].index == i);
}

TEST(bug_squad_every_class_appears_at_least_once)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    std::set<std::uint8_t> classes;
    for (Slot const& slot : roster)
        classes.insert(slot.classId);
    CHECK(classes.size() == CLASS_COUNT);
    for (std::uint8_t classId = 1; classId <= CLASS_COUNT; ++classId)
        CHECK(classes.count(classId) == 1);
}

TEST(bug_squad_every_continent_has_both_factions)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    for (Continent const continent : CONTINENTS)
    {
        std::set<Faction> sides;
        for (Slot const* slot : OnContinent(roster, continent))
            sides.insert(slot->faction);
        CHECK(sides.size() == 2);
    }
}

TEST(bug_squad_every_group_is_a_tank_a_healer_and_three_damage_dealers)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    std::uint32_t groups = 0;
    for (Slot const& slot : roster)
        groups = std::max(groups, slot.group + 1);
    CHECK(groups == 4);

    for (std::uint32_t group = 0; group < groups; ++group)
    {
        std::vector<Slot const*> const members = GroupSlots(roster, group);
        CHECK(members.size() == GROUP_SIZE);
        CHECK(GroupIsDungeonReady(members));
        int tanks = 0, healers = 0, damage = 0;
        for (Slot const* slot : members)
        {
            tanks += slot->role == Role::TANK;
            healers += slot->role == Role::HEALER;
            damage += slot->role == Role::DAMAGE;
        }
        CHECK(tanks == 1);
        CHECK(healers == 1);
        CHECK(damage == 3);
    }
}

TEST(bug_squad_northrend_and_outland_form_one_group)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    std::set<std::uint32_t> groups;
    for (Slot const* slot : OnContinent(roster, Continent::NORTHREND))
        groups.insert(slot->group);
    for (Slot const* slot : OnContinent(roster, Continent::OUTLAND))
        groups.insert(slot->group);
    CHECK(groups.size() == 1);

    std::vector<Slot const*> const group = GroupSlots(roster, *groups.begin());
    CHECK(group.size() == 5);
    CHECK(GroupIsDungeonReady(group));
}

TEST(bug_squad_a_group_never_repeats_a_class)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    for (std::uint32_t group = 0; group < 4; ++group)
    {
        std::set<std::uint8_t> classes;
        for (Slot const* slot : GroupSlots(roster, group))
            classes.insert(slot->classId);
        CHECK(classes.size() == GROUP_SIZE);
    }
}

TEST(bug_squad_a_class_is_always_on_a_race_it_may_be)
{
    for (RosterConfig const& config : { RosterConfig(), RosterConfig{ { 10, 10, 10, 10, 10 }, { 90, 90, 90, 90, 90 }, "Bug" } })
        for (Slot const& slot : BuildRoster(config))
        {
            std::vector<std::uint8_t> const races = RacesOf(slot.classId, slot.faction);
            CHECK(!races.empty());
            CHECK(std::find(races.begin(), races.end(), slot.race) != races.end());
        }
}

TEST(bug_squad_the_roster_is_the_same_every_time)
{
    RosterConfig config;
    std::vector<Slot> const first = BuildRoster(config);
    std::vector<Slot> const second = BuildRoster(config);
    CHECK(first.size() == second.size());
    for (std::size_t i = 0; i < first.size() && i < second.size(); ++i)
        CHECK(SameSlot(first[i], second[i]));
}

TEST(bug_squad_a_death_knight_only_stands_where_the_level_allows_it)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    for (Slot const& slot : roster)
    {
        CHECK(slot.level >= ClampLevel(RosterConfig().levels[IndexOf(slot.continent)]));
        if (slot.classId == ClassId::DEATH_KNIGHT)
            CHECK(slot.level >= DEATH_KNIGHT_MIN_LEVEL);
    }

    RosterConfig low;
    low.levels = { 20, 20, 20, 20, 20 };
    for (Slot const& slot : BuildRoster(low))
        CHECK(slot.classId != ClassId::DEATH_KNIGHT);

    CHECK(EffectiveLevel(ClassId::DEATH_KNIGHT, 10) == DEATH_KNIGHT_MIN_LEVEL);
    CHECK(EffectiveLevel(ClassId::DEATH_KNIGHT, 80) == 80);
    CHECK(EffectiveLevel(ClassId::MAGE, 10) == 10);
}

TEST(bug_squad_roles_follow_the_seat)
{
    CHECK(RoleOfSeat(0) == Role::TANK);
    CHECK(RoleOfSeat(1) == Role::HEALER);
    CHECK(RoleOfSeat(2) == Role::DAMAGE);
    CHECK(RoleOfSeat(4) == Role::DAMAGE);

    for (Slot const& slot : BuildRoster(RosterConfig()))
    {
        std::vector<std::uint8_t> const allowed = CandidatesOf(slot.role);
        CHECK(std::find(allowed.begin(), allowed.end(), slot.classId) != allowed.end());
    }
}

TEST(bug_squad_other_sizes_still_make_a_valid_roster)
{
    RosterConfig config;
    config.sizes = { 10, 0, 0, 0, 0 };
    std::vector<Slot> const roster = BuildRoster(config);
    CHECK(roster.size() == 10);
    CHECK(GroupIsDungeonReady(GroupSlots(roster, 0)));
    CHECK(GroupIsDungeonReady(GroupSlots(roster, 1)));

    config.sizes = { 0, 0, 0, 0, 0 };
    CHECK(BuildRoster(config).empty());

    config.sizes = { 99, 99, 99, 99, 99 };
    CHECK(BuildRoster(config).size() == MAX_SLOTS);
    CHECK(TotalSlots(config) == MAX_SLOTS);
}

TEST(bug_squad_sizes_and_levels_are_clamped)
{
    CHECK(ClampSize(-3) == 0);
    CHECK(ClampSize(4) == 4);
    CHECK(ClampSize(500) == MAX_PER_CONTINENT);
    CHECK(ClampLevel(0) == MIN_LEVEL);
    CHECK(ClampLevel(85) == 85);
    CHECK(ClampLevel(200) == MAX_LEVEL);
}

TEST(bug_squad_accounts_hold_ten_characters_each)
{
    CHECK(AccountsNeeded(0) == 0);
    CHECK(AccountsNeeded(1) == 1);
    CHECK(AccountsNeeded(10) == 1);
    CHECK(AccountsNeeded(20) == 2);
    CHECK(AccountsNeeded(21) == 3);
    CHECK(AccountsNeeded(MAX_SLOTS) == 5);
}

TEST(bug_squad_default_names_are_valid_and_unique)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    std::set<std::string> lower;
    for (Slot const& slot : roster)
    {
        CHECK(slot.name.compare(0, 3, "Bug") == 0);
        CHECK(IsValidName("Bug", slot.name));
        CHECK(!HasDash(slot.name));
        CHECK(slot.name.size() <= NAME_MAX_LENGTH);
        std::string key = slot.name;
        std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        CHECK(lower.insert(key).second);
    }
    CHECK(lower.size() == roster.size());
}

TEST(bug_squad_every_slot_has_a_valid_unique_first_name_even_at_the_largest_roster)
{
    std::set<std::string> names;
    for (std::uint32_t slot = 0; slot < MAX_SLOTS; ++slot)
    {
        std::string const name = NameFor("Bug", slot, 0);
        CHECK(IsValidName("Bug", name));
        CHECK(names.insert(name).second);
    }
    CHECK(MAX_SLOTS <= NAME_SUFFIX_COUNT);
}

TEST(bug_squad_every_word_makes_a_valid_name_with_the_longest_prefix)
{
    for (std::size_t i = 0; i < NAME_SUFFIX_COUNT; ++i)
    {
        std::string const word = NAME_SUFFIXES[i];
        CHECK(word.size() <= NAME_SUFFIX_MAX_LENGTH);
        CHECK(IsValidName("Bug", "Bug" + word));
        CHECK(IsValidName("Abcde", "Abcde" + word));
    }
}

TEST(bug_squad_the_prefix_is_cleaned)
{
    CHECK(NormalizePrefix("Bug") == "Bug");
    CHECK(NormalizePrefix("bUG") == "Bug");
    CHECK(NormalizePrefix("  b-u-g 1 ") == "Bug");
    CHECK(NormalizePrefix("") == "Bug");
    CHECK(NormalizePrefix("123") == "Bug");
    CHECK(NormalizePrefix("Verylongprefix") == "Veryl");
}

TEST(bug_squad_a_name_must_be_a_name_the_client_takes)
{
    CHECK(IsValidName("Bug", "Bugfinder"));
    CHECK(!IsValidName("Bug", "bugfinder"));
    CHECK(!IsValidName("Bug", "BugFinder"));
    CHECK(!IsValidName("Bug", "Bug finder"));
    CHECK(!IsValidName("Bug", "Bug1"));
    CHECK(!IsValidName("Bug", "Bugggy"));
    CHECK(!IsValidName("Bug", "Bugfinderandmore"));
    CHECK(!IsValidName("Bug", "Fox"));
    CHECK(!IsValidName("Bug", ""));
    CHECK(!IsValidName("Bug", "Bug\xC3\xA9"));
}

TEST(bug_squad_a_taken_name_gets_another_word)
{
    RosterConfig config;
    std::vector<Slot> const roster = BuildRoster(config);

    std::set<std::string> used;
    CHECK(PickName(config.namePrefix, roster[0].index, used) == roster[0].name);
    CHECK(used.count(LowerCase(roster[0].name)) == 1);

    // The first word is taken (by any case), so the next attempt is used, and it is taken for good.
    std::set<std::string> taken = { LowerCase(roster[1].name) };
    std::string const second = PickName(config.namePrefix, roster[1].index, taken);
    CHECK(!second.empty());
    CHECK(second != roster[1].name);
    CHECK(IsValidName(config.namePrefix, second));
    CHECK(taken.count(LowerCase(second)) == 1);
}

TEST(bug_squad_the_game_may_turn_a_name_down)
{
    std::set<std::string> used;
    std::string const first = NameFor("Bug", 3, 0);
    std::string const picked = PickName("Bug", 3, used, [&](std::string const& name) { return name == first; });
    CHECK(!picked.empty());
    CHECK(picked != first);
    CHECK(picked == NameFor("Bug", 3, 1));

    std::set<std::string> none;
    CHECK(PickName("Bug", 3, none, [](std::string const&) { return true; }).empty());
}

TEST(bug_squad_a_roster_gets_unique_names_when_some_are_taken)
{
    RosterConfig config;
    std::vector<Slot> const roster = BuildRoster(config);
    std::set<std::string> used = { "bughound", "bugwolf", "bugant" };
    std::set<std::string> names;
    for (Slot const& slot : roster)
    {
        std::string const name = PickName(config.namePrefix, slot.index, used);
        CHECK(!name.empty());
        CHECK(names.insert(name).second);
        CHECK(LowerCase(name) != "bughound");
    }
    CHECK(names.size() == roster.size());
}

TEST(bug_squad_the_races_are_spread_inside_a_side)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    std::map<std::uint8_t, int> count;
    for (Slot const& slot : roster)
        ++count[slot.race];
    CHECK(count.size() >= 7);
    for (auto const& entry : count)
        CHECK(entry.second <= 4);
}
