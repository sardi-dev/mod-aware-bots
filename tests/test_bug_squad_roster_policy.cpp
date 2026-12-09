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

TEST(bug_squad_each_continent_has_one_faction_and_both_play_overall)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    // The decided defaults: Pandaria Horde, Eastern Kingdoms Alliance, Kalimdor Horde, Northrend and Outland Alliance.
    Faction const expected[CONTINENT_COUNT] = { Faction::HORDE, Faction::ALLIANCE, Faction::HORDE, Faction::ALLIANCE,
                                                Faction::ALLIANCE };
    std::set<Faction> overall;
    for (Continent const continent : CONTINENTS)
        for (Slot const* slot : OnContinent(roster, continent))
        {
            CHECK(slot->faction == expected[IndexOf(continent)]);
            overall.insert(slot->faction);
        }
    CHECK(overall.size() == 2);
}

TEST(bug_squad_every_group_is_one_faction_and_dungeon_ready)
{
    std::vector<Slot> const roster = BuildRoster(RosterConfig());
    for (std::uint32_t group = 0; group < 4; ++group)
    {
        std::vector<Slot const*> const slots = GroupSlots(roster, group);
        CHECK(slots.size() == GROUP_SIZE);
        CHECK(GroupIsOneFaction(slots));
        CHECK(GroupIsDungeonReady(slots));
    }
}

TEST(bug_squad_the_faction_of_a_continent_can_be_flipped)
{
    RosterConfig config;
    config.factions = { Faction::ALLIANCE, Faction::HORDE, Faction::ALLIANCE, Faction::HORDE, Faction::HORDE };
    std::vector<Slot> const roster = BuildRoster(config);
    for (Slot const* slot : OnContinent(roster, Continent::PANDARIA))
        CHECK(slot->faction == Faction::ALLIANCE);
    for (Slot const* slot : OnContinent(roster, Continent::EASTERN_KINGDOMS))
        CHECK(slot->faction == Faction::HORDE);
    for (Slot const* slot : OnContinent(roster, Continent::OUTLAND))
        CHECK(slot->faction == Faction::HORDE);
    for (std::uint32_t group = 0; group < 4; ++group)
        CHECK(GroupIsOneFaction(GroupSlots(roster, group)));
}

TEST(bug_squad_a_shared_group_follows_the_faction_of_its_first_continent)
{
    RosterConfig config;  // Northrend 3 + Outland 2 are one group
    config.factions = { Faction::HORDE, Faction::HORDE, Faction::HORDE, Faction::HORDE, Faction::ALLIANCE };
    std::vector<Slot> const roster = BuildRoster(config);
    for (Slot const* slot : OnContinent(roster, Continent::NORTHREND))
        CHECK(slot->faction == Faction::HORDE);
    for (Slot const* slot : OnContinent(roster, Continent::OUTLAND))
        CHECK(slot->faction == Faction::HORDE);
}

TEST(bug_squad_all_factions_on_one_side_still_make_a_roster)
{
    RosterConfig config;
    config.factions = { Faction::HORDE, Faction::HORDE, Faction::HORDE, Faction::HORDE, Faction::HORDE };
    std::vector<Slot> const roster = BuildRoster(config);
    CHECK(roster.size() == 20);
    for (Slot const& slot : roster)
        CHECK(slot.faction == Faction::HORDE);
}

TEST(bug_squad_a_faction_is_read_from_text)
{
    CHECK(ParseFaction("Horde", Faction::ALLIANCE) == Faction::HORDE);
    CHECK(ParseFaction(" alliance ", Faction::HORDE) == Faction::ALLIANCE);
    CHECK(ParseFaction("HORDE", Faction::ALLIANCE) == Faction::HORDE);
    CHECK(ParseFaction("neutral", Faction::HORDE) == Faction::HORDE);
    CHECK(ParseFaction("", Faction::ALLIANCE) == Faction::ALLIANCE);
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
    RosterConfig largest;
    largest.sizes = { 10, 10, 10, 10, 10 };
    largest.levels = { 90, 90, 90, 90, 90 };
    for (RosterConfig const& config : { RosterConfig(), largest })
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

namespace
{
bool IsAllianceRace(std::uint8_t race)
{
    using namespace RaceId;
    return race == HUMAN || race == DWARF || race == NIGHT_ELF || race == GNOME || race == DRAENEI || race == WORGEN ||
        race == PANDAREN_ALLIANCE;
}
}  // namespace

TEST(bug_squad_every_class_has_races_on_both_sides_and_none_on_the_wrong_side)
{
    for (std::uint8_t classId = 1; classId <= CLASS_COUNT; ++classId)
        for (Faction const faction : { Faction::ALLIANCE, Faction::HORDE })
        {
            std::vector<std::uint8_t> const races = RacesOf(classId, faction);
            CHECK(!races.empty());
            std::set<std::uint8_t> unique(races.begin(), races.end());
            CHECK(unique.size() == races.size());
            for (std::uint8_t const race : races)
                CHECK(IsAllianceRace(race) == (faction == Faction::ALLIANCE));
        }
}

TEST(bug_squad_pandaren_are_never_the_neutral_race)
{
    for (std::uint8_t classId = 1; classId <= CLASS_COUNT; ++classId)
        for (Faction const faction : { Faction::ALLIANCE, Faction::HORDE })
            for (std::uint8_t const race : RacesOf(classId, faction))
            {
                CHECK(race != RaceId::PANDAREN_NEUTRAL);
                CHECK(race != RaceId::PANDAREN_ALLIANCE || faction == Faction::ALLIANCE);
                CHECK(race != RaceId::PANDAREN_HORDE || faction == Faction::HORDE);
            }
    RosterConfig largest;
    largest.sizes = { 10, 10, 10, 10, 10 };
    for (Slot const& slot : BuildRoster(largest))
        CHECK(slot.race != RaceId::PANDAREN_NEUTRAL);
}

TEST(bug_squad_the_new_races_are_offered_to_the_classes_that_may_be_them)
{
    using namespace RaceId;
    auto has = [](std::uint8_t classId, Faction faction, std::uint8_t race) {
        std::vector<std::uint8_t> const races = RacesOf(classId, faction);
        return std::find(races.begin(), races.end(), race) != races.end();
    };
    CHECK(has(ClassId::DRUID, Faction::ALLIANCE, WORGEN));
    CHECK(has(ClassId::WARRIOR, Faction::HORDE, GOBLIN));
    CHECK(has(ClassId::MONK, Faction::HORDE, PANDAREN_HORDE));
    CHECK(has(ClassId::MONK, Faction::ALLIANCE, PANDAREN_ALLIANCE));
    // 5.4.8 character creation: no worgen paladin or monk, no goblin druid or monk, no pandaren death knight or druid.
    CHECK(!has(ClassId::PALADIN, Faction::ALLIANCE, WORGEN));
    CHECK(!has(ClassId::MONK, Faction::ALLIANCE, WORGEN));
    CHECK(!has(ClassId::DRUID, Faction::HORDE, GOBLIN));
    CHECK(!has(ClassId::MONK, Faction::HORDE, GOBLIN));
    CHECK(!has(ClassId::DEATH_KNIGHT, Faction::ALLIANCE, PANDAREN_ALLIANCE));
    CHECK(!has(ClassId::DRUID, Faction::HORDE, PANDAREN_HORDE));
}

TEST(bug_squad_a_large_roster_uses_the_new_races)
{
    RosterConfig largest;
    largest.sizes = { 10, 10, 10, 10, 10 };
    std::set<std::uint8_t> races;
    for (Slot const& slot : BuildRoster(largest))
        races.insert(slot.race);
    CHECK(races.count(RaceId::WORGEN) == 1);
    CHECK(races.count(RaceId::GOBLIN) == 1);
    CHECK(races.count(RaceId::PANDAREN_ALLIANCE) == 1);
    CHECK(races.count(RaceId::PANDAREN_HORDE) == 1);
}

TEST(bug_squad_guild_names_follow_the_charter_rules)
{
    CHECK(CleanGuildName("Bug Squad", "x") == "Bug Squad");
    CHECK(CleanGuildName("  Bug   Squad  ", "x") == "Bug Squad");
    CHECK(CleanGuildName("Bug Squad 2", "x") == "x");
    CHECK(CleanGuildName("Bug-Squad", "x") == "x");
    CHECK(CleanGuildName("", "x") == "x");
    CHECK(CleanGuildName("A", "x") == "x");
    CHECK(CleanGuildName("Buuug Squad", "x") == "x");
    CHECK(CleanGuildName("Abcdefghijklmnopqrstuvwxy", "x") == "x");  // 25 letters
    CHECK(CleanGuildName("Abcdefghijklmnopqrstuvwx", "x") == "Abcdefghijklmnopqrstuvwx");  // 24
    CHECK(CleanGuildName("Bug Squ\xC3\xA4" "d", "x") == "x");
    CHECK(!HasDash(DEFAULT_HORDE_GUILD) && !HasDash(DEFAULT_ALLIANCE_GUILD));
    CHECK(CleanGuildName(DEFAULT_HORDE_GUILD, "x") == DEFAULT_HORDE_GUILD);
    CHECK(CleanGuildName(DEFAULT_ALLIANCE_GUILD, "x") == DEFAULT_ALLIANCE_GUILD);
}

TEST(bug_squad_the_two_guilds_have_different_names)
{
    CHECK(GuildNameFor(Faction::HORDE, "Bug Squad", "Bug Squad Alliance") == "Bug Squad");
    CHECK(GuildNameFor(Faction::ALLIANCE, "Bug Squad", "Bug Squad Alliance") == "Bug Squad Alliance");
    CHECK(GuildNameFor(Faction::ALLIANCE, "Bug Squad", "bug squad") == DEFAULT_ALLIANCE_GUILD);
    CHECK(GuildNameFor(Faction::ALLIANCE, "Bug Squad Alliance", "Bug Squad Alliance") == "Bug Squad Allies");
    CHECK(GuildNameFor(Faction::ALLIANCE, "Bug Squad", "") == DEFAULT_ALLIANCE_GUILD);
    CHECK(GuildNameFor(Faction::HORDE, "!!", "Bug Squad Alliance") == "Bug Squad");
}

TEST(bug_squad_eastern_kingdoms_is_map_zero_and_a_valid_placement_target)
{
    CHECK(MapOf(Continent::EASTERN_KINGDOMS) == 0);
    std::set<std::uint32_t> maps;
    for (Continent const continent : CONTINENTS)
        maps.insert(MapOf(continent));
    CHECK(maps.size() == CONTINENT_COUNT);  // map 0 is one of five different maps, not "no map"

    // Initial placement: a level 10 bot made in Kalimdor (map 1) goes to Eastern Kingdoms (map 0).
    CHECK(NextPlacementStep(false, true, 0, 10, 10, 1, true) == PlacementStep::PLACE);
    // Retry: it could not be moved a moment ago, and can now; and not while it cannot.
    CHECK(NextPlacementStep(false, true, 0, 10, 10, 1, false) == PlacementStep::NONE);
    CHECK(NextPlacementStep(false, true, 0, 10, 10, 1, true) == PlacementStep::PLACE);
    // Arrived: the marker is saved, whatever else it is doing.
    CHECK(NextPlacementStep(false, true, 0, 10, 10, 0, false) == PlacementStep::MARK_PLACED);
    // Revive and later passes: the saved marker ends it.
    CHECK(NextPlacementStep(true, true, 0, 10, 10, 1, true) == PlacementStep::NONE);
    // A character the roster does not know has no target map, whatever map id it stands on.
    CHECK(NextPlacementStep(false, false, 0, 10, 10, 0, true) == PlacementStep::NONE);
    CHECK(NextPlacementStep(false, true, 0, 0, 10, 1, true) == PlacementStep::NONE);
    // Not leveled to its placed level yet.
    CHECK(NextPlacementStep(false, true, 0, 10, 3, 1, true) == PlacementStep::NONE);
}

TEST(bug_squad_the_squad_reserves_its_slots_inside_the_pool_target)
{
    CHECK(SquadReserve(20, 800) == 20);
    CHECK(RandomPoolTarget(800, 20) == 780);
    CHECK(SquadReserve(20, 12) == 12);  // never more than the target: online bots never pass the cap
    CHECK(RandomPoolTarget(12, SquadReserve(20, 12)) == 0);
    CHECK(RandomPoolTarget(0, SquadReserve(20, 0)) == 0);
    // Full pool before the squad: the surplus is dropped once, then the pool stays at its reduced target.
    CHECK(SurplusToDrop(800, RandomPoolTarget(800, 20)) == 20);
    CHECK(SurplusToDrop(780, 780) == 0);
    CHECK(SurplusToDrop(500, 780) == 0);
    // The squad and the random bots together never pass the target.
    for (std::uint32_t target : { 0u, 5u, 20u, 21u, 800u })
        CHECK(SquadReserve(20, target) + RandomPoolTarget(target, SquadReserve(20, target)) <= target);
}

TEST(bug_squad_characters_keep_their_seats_when_the_roster_changes)
{
    RosterConfig config;
    std::vector<Slot> const roster = BuildRoster(config);
    std::vector<Character> characters;
    for (Slot const& slot : roster)
        characters.push_back({ 100 + slot.index, slot.index + 1, slot.classId, slot.race });

    Assignment whole = AssignCharacters(roster, characters);
    CHECK(whole.members.size() == roster.size());
    CHECK(whole.stranded.empty());
    CHECK(whole.missingSlots.empty());

    // A smaller first team shifts the later slots: characters whose slot changed class or race are stranded, the others stay.
    RosterConfig smaller = config;
    smaller.sizes = { 3, 5, 5, 3, 2 };
    std::vector<Slot> const shifted = BuildRoster(smaller);
    Assignment moved = AssignCharacters(shifted, characters);
    CHECK(moved.members.size() + moved.stranded.size() == characters.size());
    CHECK(!moved.stranded.empty());
    for (auto const& member : moved.members)
    {
        CHECK(member.second < shifted.size());
        CHECK(shifted[member.second].classId == roster[member.second].classId);
        CHECK(shifted[member.second].race == roster[member.second].race);
        CHECK(characters[member.second].guid == member.first);
    }
    // Every slot of the new roster has a character or is reported missing, none twice.
    CHECK(moved.members.size() + moved.missingSlots.size() == shifted.size());

    // A character without a saved seat is no squad member; two on one seat: the first keeps it.
    std::vector<Character> odd = { { 1, 0, ClassId::WARRIOR, RaceId::HUMAN },
                                   { 2, roster[0].index + 1, roster[0].classId, roster[0].race },
                                   { 3, roster[0].index + 1, roster[0].classId, roster[0].race },
                                   { 4, 999, ClassId::MAGE, RaceId::HUMAN } };
    Assignment strange = AssignCharacters(roster, odd);
    CHECK(strange.members.size() == 1);
    CHECK(strange.members[0].first == 2);
    CHECK(strange.stranded.size() == 3);
    CHECK(strange.missingSlots.size() == roster.size() - 1);
}

TEST(bug_squad_a_continent_that_shares_a_group_with_another_is_reported)
{
    RosterConfig config;
    CHECK(FactionConflicts(config).empty());

    config.factions = { Faction::HORDE, Faction::ALLIANCE, Faction::HORDE, Faction::HORDE, Faction::ALLIANCE };
    std::vector<Continent> const conflicts = FactionConflicts(config);
    CHECK(conflicts.size() == 1);  // Outland shares Northrend's group, so it follows Northrend
    CHECK(conflicts[0] == Continent::OUTLAND);

    config.sizes = { 5, 5, 5, 5, 5 };  // every continent has its own groups: nothing to report
    CHECK(FactionConflicts(config).empty());
}

TEST(bug_squad_an_account_name_that_a_random_bot_account_has_is_refused)
{
    CHECK(NameIsNumbered("rndbot12", "rndbot", 100));
    CHECK(!NameIsNumbered("rndbot120", "rndbot", 100));
    CHECK(!NameIsNumbered("bugsquad0", "rndbot", 100));
    CHECK(!NameIsNumbered("rndbot", "rndbot", 100));
    CHECK(!NameIsNumbered("rndbotx", "rndbot", 100));
    CHECK(!NameIsNumbered("rndbot012", "rndbot", 100));
    CHECK(NameIsNumbered("rndbot0", "rndbot", 1));
    CHECK(!NameIsNumbered("rndbot1", "rndbot", 1));
    CHECK(!NameIsNumbered("rndbot99999999999", "rndbot", 4000000000u));
}
