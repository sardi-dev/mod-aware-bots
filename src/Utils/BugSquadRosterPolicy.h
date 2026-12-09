/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_BUG_SQUAD_ROSTER_POLICY_H
#define AWARE_BOTS_BUG_SQUAD_ROSTER_POLICY_H

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "ArenaNames.h"

// The roster of the Bug Squad: which of the squad's characters are which class, role, faction, race and name, for
// a given set of team sizes. Free of game types, so tests/ can run it; the module maps the numbers to the game's enums.
//
// The same input always gives the same roster, so the characters can be matched to their slot again after a restart.
//  - Slots are numbered continent by continent (Pandaria, Eastern Kingdoms, Kalimdor, Northrend, Outland), as the sizes
//    list them. Slots are cut into dungeon groups of five in that order, so the default 3 Northrend + 2 Outland slots form
//    one group. Inside a group the first seat is the tank, the second the healer, the others deal damage.
//  - A slot's class is the least used one of its role's classes that is not in its group yet (ties go to the order of the
//    list), so every class appears once a roster has enough slots, and a group never has a class twice while it can avoid it.
//  - A death knight needs level 55, so it is only drawn for a continent whose start level allows it.
//  - A dungeon group is one faction (a mixed group or guild needs the core's two-side options, which the realm leaves off).
//    Each continent has a configured faction; a group takes the faction of the continent of its first seat, so the 3
//    Northrend and 2 Outland slots of the default roster are one faction whatever Outland is set to. Both factions play
//    when the continents are set to both.
//  - Races are every race the client lets a class be on its side, worgen, goblin and the two pandaren sides included. The
//    neutral pandaren (race 24, which picks a side in the Wandering Isle) is never used: a placed bot is a Horde or an
//    Alliance pandaren from the start (races 25 and 26, as the core's faction and race change make them).
namespace BugSquadRosterPolicy
{
enum class Continent : std::uint8_t
{
    PANDARIA,
    EASTERN_KINGDOMS,
    KALIMDOR,
    NORTHREND,
    OUTLAND
};
constexpr std::size_t CONTINENT_COUNT = 5;

enum class Role : std::uint8_t
{
    TANK,
    HEALER,
    DAMAGE
};

enum class Faction : std::uint8_t
{
    ALLIANCE,
    HORDE
};

// A dungeon group has a tank, a healer and three damage dealers.
constexpr std::uint32_t GROUP_SIZE = 5;
// One account holds ten characters; a continent's team never needs more than two groups.
constexpr std::uint32_t MAX_PER_CONTINENT = 10;
constexpr std::uint32_t CHARACTERS_PER_ACCOUNT = 10;
constexpr std::uint32_t MAX_SLOTS = MAX_PER_CONTINENT * CONTINENT_COUNT;
// The heroic start level is 55 and a character below 56 still counts as "not started" to the random-bot manager, so a death
// knight is placed at 56 at the lowest.
constexpr std::uint32_t DEATH_KNIGHT_MIN_LEVEL = 56;
constexpr std::uint32_t MIN_LEVEL = 1;
constexpr std::uint32_t MAX_LEVEL = 90;

// The ids of 5.4.8 (ChrClasses and ChrRaces), so the module can cast them to its enums.
namespace ClassId
{
constexpr std::uint8_t WARRIOR = 1;
constexpr std::uint8_t PALADIN = 2;
constexpr std::uint8_t HUNTER = 3;
constexpr std::uint8_t ROGUE = 4;
constexpr std::uint8_t PRIEST = 5;
constexpr std::uint8_t DEATH_KNIGHT = 6;
constexpr std::uint8_t SHAMAN = 7;
constexpr std::uint8_t MAGE = 8;
constexpr std::uint8_t WARLOCK = 9;
constexpr std::uint8_t MONK = 10;
constexpr std::uint8_t DRUID = 11;
}  // namespace ClassId
constexpr std::uint32_t CLASS_COUNT = 11;

namespace RaceId
{
constexpr std::uint8_t HUMAN = 1;
constexpr std::uint8_t ORC = 2;
constexpr std::uint8_t DWARF = 3;
constexpr std::uint8_t NIGHT_ELF = 4;
constexpr std::uint8_t UNDEAD = 5;
constexpr std::uint8_t TAUREN = 6;
constexpr std::uint8_t GNOME = 7;
constexpr std::uint8_t TROLL = 8;
constexpr std::uint8_t GOBLIN = 9;
constexpr std::uint8_t BLOOD_ELF = 10;
constexpr std::uint8_t DRAENEI = 11;
constexpr std::uint8_t WORGEN = 22;
constexpr std::uint8_t PANDAREN_NEUTRAL = 24;  // never used for a squad character
constexpr std::uint8_t PANDAREN_ALLIANCE = 25;
constexpr std::uint8_t PANDAREN_HORDE = 26;
// One more than the highest race id, for the use counters.
constexpr std::uint32_t COUNT = 27;
}  // namespace RaceId

constexpr std::uint8_t GENDER_MALE = 0;
constexpr std::uint8_t GENDER_FEMALE = 1;

// The map each continent lives on (Map.dbc).
constexpr std::uint32_t MapOf(Continent continent)
{
    switch (continent)
    {
        case Continent::PANDARIA:
            return 870;
        case Continent::EASTERN_KINGDOMS:
            return 0;
        case Continent::KALIMDOR:
            return 1;
        case Continent::NORTHREND:
            return 571;
        case Continent::OUTLAND:
            return 530;
    }
    return 0;
}

// The key part of the configuration (AiPlayerbot.BugSquad.<Name>) and the label of the logs.
constexpr char const* NameOf(Continent continent)
{
    switch (continent)
    {
        case Continent::PANDARIA:
            return "Pandaria";
        case Continent::EASTERN_KINGDOMS:
            return "EasternKingdoms";
        case Continent::KALIMDOR:
            return "Kalimdor";
        case Continent::NORTHREND:
            return "Northrend";
        case Continent::OUTLAND:
            return "Outland";
    }
    return "?";
}

inline constexpr std::array<Continent, CONTINENT_COUNT> CONTINENTS = {
    Continent::PANDARIA, Continent::EASTERN_KINGDOMS, Continent::KALIMDOR, Continent::NORTHREND, Continent::OUTLAND,
};

struct RosterConfig
{
    // Characters per continent, in CONTINENTS order.
    std::array<std::uint32_t, CONTINENT_COUNT> sizes = { 5, 5, 5, 3, 2 };
    // The level each continent's team is placed at; the sweep moves it up zone by zone (phase 2).
    std::array<std::uint32_t, CONTINENT_COUNT> levels = { 85, 10, 10, 68, 58 };
    std::string namePrefix = "Bug";
    // The faction of each continent's team; a group takes the faction of its first seat's continent. Alternating by team.
    std::array<Faction, CONTINENT_COUNT> factions = { Faction::HORDE, Faction::ALLIANCE, Faction::HORDE, Faction::ALLIANCE,
                                                      Faction::ALLIANCE };
};

inline std::size_t IndexOf(Continent continent)
{
    return static_cast<std::size_t>(continent);
}

inline char const* FactionName(Faction faction)
{
    return faction == Faction::HORDE ? "Horde" : "Alliance";
}

// The faction named in the configuration ("Horde" or "Alliance", any case); `fallback` for anything else.
inline Faction ParseFaction(std::string const& text, Faction fallback)
{
    std::string lower;
    for (char const c : text)
        if (!std::isspace(static_cast<unsigned char>(c)))
            lower += char(std::tolower(static_cast<unsigned char>(c)));
    if (lower == "horde")
        return Faction::HORDE;
    if (lower == "alliance")
        return Faction::ALLIANCE;
    return fallback;
}

// The size read from the configuration, kept inside what one team can hold.
inline std::uint32_t ClampSize(std::int64_t size)
{
    return static_cast<std::uint32_t>(std::min<std::int64_t>(std::max<std::int64_t>(size, 0), MAX_PER_CONTINENT));
}

inline std::uint32_t ClampLevel(std::int64_t level)
{
    return static_cast<std::uint32_t>(std::min<std::int64_t>(std::max<std::int64_t>(level, MIN_LEVEL), MAX_LEVEL));
}

// The level a character of this class gets: a death knight never starts below its own start level.
inline std::uint32_t EffectiveLevel(std::uint8_t classId, std::uint32_t level)
{
    return classId == ClassId::DEATH_KNIGHT ? std::max(level, DEATH_KNIGHT_MIN_LEVEL) : level;
}

inline std::uint32_t TotalSlots(RosterConfig const& config)
{
    std::uint32_t total = 0;
    for (std::uint32_t size : config.sizes)
        total += std::min(size, MAX_PER_CONTINENT);
    return total;
}

// How many accounts of ten characters the roster needs.
inline std::uint32_t AccountsNeeded(std::uint32_t slots)
{
    return (slots + CHARACTERS_PER_ACCOUNT - 1) / CHARACTERS_PER_ACCOUNT;
}

inline constexpr std::array<std::uint8_t, 5> TANK_CLASSES = {
    ClassId::WARRIOR, ClassId::PALADIN, ClassId::DEATH_KNIGHT, ClassId::DRUID, ClassId::MONK,
};
inline constexpr std::array<std::uint8_t, 5> HEALER_CLASSES = {
    ClassId::PRIEST, ClassId::PALADIN, ClassId::SHAMAN, ClassId::DRUID, ClassId::MONK,
};
// Every class deals damage in one of its specializations.
inline constexpr std::array<std::uint8_t, CLASS_COUNT> DAMAGE_CLASSES = {
    ClassId::DEATH_KNIGHT, ClassId::MAGE,   ClassId::ROGUE,  ClassId::HUNTER, ClassId::WARLOCK, ClassId::DRUID,
    ClassId::SHAMAN,       ClassId::PRIEST, ClassId::PALADIN, ClassId::WARRIOR, ClassId::MONK,
};

inline std::vector<std::uint8_t> CandidatesOf(Role role)
{
    switch (role)
    {
        case Role::TANK:
            return std::vector<std::uint8_t>(TANK_CLASSES.begin(), TANK_CLASSES.end());
        case Role::HEALER:
            return std::vector<std::uint8_t>(HEALER_CLASSES.begin(), HEALER_CLASSES.end());
        case Role::DAMAGE:
            break;
    }
    return std::vector<std::uint8_t>(DAMAGE_CLASSES.begin(), DAMAGE_CLASSES.end());
}

// The races a class may be on each side: the 5.4.8 character creation table (the world database's playercreateinfo rows),
// worgen, goblin and the Horde and Alliance pandaren included, never the neutral pandaren.
inline std::vector<std::uint8_t> RacesOf(std::uint8_t classId, Faction faction)
{
    using namespace RaceId;
    bool const alliance = faction == Faction::ALLIANCE;
    switch (classId)
    {
        case ClassId::WARRIOR:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, NIGHT_ELF, GNOME, DRAENEI, WORGEN, PANDAREN_ALLIANCE }
                            : std::vector<std::uint8_t>{ ORC, UNDEAD, TAUREN, TROLL, GOBLIN, BLOOD_ELF, PANDAREN_HORDE };
        case ClassId::PALADIN:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, DRAENEI } : std::vector<std::uint8_t>{ TAUREN, BLOOD_ELF };
        case ClassId::HUNTER:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, NIGHT_ELF, DRAENEI, WORGEN, PANDAREN_ALLIANCE }
                            : std::vector<std::uint8_t>{ ORC, UNDEAD, TAUREN, TROLL, GOBLIN, BLOOD_ELF, PANDAREN_HORDE };
        case ClassId::ROGUE:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, NIGHT_ELF, GNOME, WORGEN, PANDAREN_ALLIANCE }
                            : std::vector<std::uint8_t>{ ORC, UNDEAD, TROLL, GOBLIN, BLOOD_ELF, PANDAREN_HORDE };
        case ClassId::PRIEST:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, NIGHT_ELF, GNOME, DRAENEI, WORGEN, PANDAREN_ALLIANCE }
                            : std::vector<std::uint8_t>{ UNDEAD, TAUREN, TROLL, GOBLIN, BLOOD_ELF, PANDAREN_HORDE };
        case ClassId::DEATH_KNIGHT:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, NIGHT_ELF, GNOME, DRAENEI, WORGEN }
                            : std::vector<std::uint8_t>{ ORC, UNDEAD, TAUREN, TROLL, GOBLIN, BLOOD_ELF };
        case ClassId::SHAMAN:
            return alliance ? std::vector<std::uint8_t>{ DWARF, DRAENEI, PANDAREN_ALLIANCE }
                            : std::vector<std::uint8_t>{ ORC, TAUREN, TROLL, GOBLIN, PANDAREN_HORDE };
        case ClassId::MAGE:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, NIGHT_ELF, GNOME, DRAENEI, WORGEN, PANDAREN_ALLIANCE }
                            : std::vector<std::uint8_t>{ ORC, UNDEAD, TROLL, GOBLIN, BLOOD_ELF, PANDAREN_HORDE };
        case ClassId::WARLOCK:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, GNOME, WORGEN }
                            : std::vector<std::uint8_t>{ ORC, UNDEAD, TROLL, GOBLIN, BLOOD_ELF };
        case ClassId::MONK:
            return alliance ? std::vector<std::uint8_t>{ HUMAN, DWARF, NIGHT_ELF, GNOME, DRAENEI, PANDAREN_ALLIANCE }
                            : std::vector<std::uint8_t>{ ORC, UNDEAD, TAUREN, TROLL, BLOOD_ELF, PANDAREN_HORDE };
        case ClassId::DRUID:
            return alliance ? std::vector<std::uint8_t>{ NIGHT_ELF, WORGEN } : std::vector<std::uint8_t>{ TAUREN, TROLL };
        default:
            return {};
    }
}

// Names: the prefix and one of these words, letters only, as the client asks. All are short enough that a prefix of up to
// five letters stays within the twelve of a character name; none is a name or a word of the game.
inline constexpr char const* NAME_SUFFIXES[] = {
    "swatter", "finder",  "hunter", "sniffer", "tracker", "catcher", "scout",   "ranger",  "seeker",  "spotter",
    "warden",  "patrol",  "sweeper", "checker", "prowler", "stalker", "hound",   "hawk",    "owl",     "fox",
    "wolf",    "crow",    "moth",   "wasp",    "beetle",  "spider",  "ant",     "bee",     "cricket", "mantis",
    "gnat",    "flea",    "tick",   "mite",    "worm",    "grub",    "larva",   "aphid",   "weevil",  "cicada",
    "locust",  "hornet",  "firefly", "mender",  "fixer",   "tinker",  "binder",  "sealer",  "buffer", "wiper",
    "lantern", "compass", "ledger", "notary",  "sleuth",  "snoop",   "peeper",  "gazer",   "watcher", "lookout",
    "pointer", "marker",  "badger", "otter",
};
constexpr std::size_t NAME_SUFFIX_COUNT = std::size(NAME_SUFFIXES);
// A step that has no common factor with the number of suffixes, so consecutive slots never meet the same word.
constexpr std::size_t NAME_SLOT_STRIDE = 37;
constexpr std::size_t NAME_ATTEMPT_STRIDE = 11;
constexpr std::size_t NAME_PREFIX_MAX_LENGTH = 5;
constexpr std::size_t NAME_SUFFIX_MAX_LENGTH = 7;
constexpr std::size_t NAME_MIN_LENGTH = 2;
constexpr std::size_t NAME_MAX_LENGTH = 12;
constexpr std::uint32_t NAME_MAX_ATTEMPTS = 20;

// The prefix as the first part of every name: letters only, first one a capital, the rest lower case, at most five.
// An empty or unusable prefix gives "Bug".
inline std::string NormalizePrefix(std::string const& prefix)
{
    std::string out;
    for (char const c : prefix)
    {
        if (out.size() >= NAME_PREFIX_MAX_LENGTH)
            break;
        if (std::isalpha(static_cast<unsigned char>(c)) && static_cast<unsigned char>(c) < 128)
            out += out.empty() ? char(std::toupper(static_cast<unsigned char>(c))) : char(std::tolower(static_cast<unsigned char>(c)));
    }
    return out.empty() ? std::string("Bug") : out;
}

// The name of a slot: the prefix and a word. A later attempt is another word, for a name the game or an earlier character
// holds already.
inline std::string NameFor(std::string const& prefix, std::uint32_t slot, std::uint32_t attempt)
{
    std::size_t const index = (std::size_t(slot) * NAME_SLOT_STRIDE + std::size_t(attempt) * NAME_ATTEMPT_STRIDE) % NAME_SUFFIX_COUNT;
    return NormalizePrefix(prefix) + NAME_SUFFIXES[index];
}

// What the client and the core accept: 2 to 12 letters, the first a capital, no letter three times in a row, nothing on the
// block list, and the prefix at the start.
inline bool IsValidName(std::string const& prefix, std::string const& name)
{
    if (name.size() < NAME_MIN_LENGTH || name.size() > NAME_MAX_LENGTH)
        return false;

    std::string const start = NormalizePrefix(prefix);
    if (name.compare(0, start.size(), start) != 0)
        return false;

    for (std::size_t i = 0; i < name.size(); ++i)
    {
        unsigned char const c = static_cast<unsigned char>(name[i]);
        if (c >= 128 || !std::isalpha(c))
            return false;
        if (i == 0 ? !std::isupper(c) : !std::islower(c))
            return false;
        if (i >= 2 && name[i] == name[i - 1] && name[i] == name[i - 2])
            return false;
    }
    return !ArenaNames::ContainsBlockedWord(name);
}

struct Slot
{
    std::uint32_t index = 0;      // position in the roster; stable for a configuration
    Continent continent = Continent::PANDARIA;
    std::uint32_t group = 0;      // the dungeon group (five slots in a row)
    std::uint32_t seat = 0;       // position in the group
    Role role = Role::DAMAGE;
    std::uint8_t classId = 0;
    Faction faction = Faction::ALLIANCE;
    std::uint8_t race = 0;
    std::uint8_t gender = GENDER_MALE;
    std::uint32_t level = 0;      // the placed level of the team, already raised for a death knight
    std::string name;             // the first choice; the module asks NameFor again when it is taken
};

inline Role RoleOfSeat(std::uint32_t seat)
{
    return seat == 0 ? Role::TANK : seat == 1 ? Role::HEALER : Role::DAMAGE;
}

inline std::uint8_t PickClass(Role role, std::uint32_t level, std::array<std::uint32_t, 16> const& used,
                              std::set<std::uint8_t> const& inGroup)
{
    std::uint8_t best = 0;
    std::uint32_t bestUse = 0;
    bool bestFree = false;
    for (std::uint8_t const classId : CandidatesOf(role))
    {
        if (classId == ClassId::DEATH_KNIGHT && level < DEATH_KNIGHT_MIN_LEVEL)
            continue;

        bool const free = inGroup.count(classId) == 0;
        std::uint32_t const use = used[classId];
        if (!best || (free && !bestFree) || (free == bestFree && use < bestUse))
        {
            best = classId;
            bestUse = use;
            bestFree = free;
        }
    }
    return best;
}

inline std::uint8_t PickRace(std::uint8_t classId, Faction faction, std::array<std::uint32_t, RaceId::COUNT> const& used)
{
    std::uint8_t best = 0;
    std::uint32_t bestUse = 0;
    for (std::uint8_t const race : RacesOf(classId, faction))
        if (!best || used[race] < bestUse)
        {
            best = race;
            bestUse = used[race];
        }
    return best;
}

// The whole roster for a configuration.
inline std::vector<Slot> BuildRoster(RosterConfig const& config)
{
    std::vector<Slot> roster;
    std::array<std::uint32_t, 16> classUse = {};
    std::array<std::uint32_t, RaceId::COUNT> raceUse = {};
    std::set<std::uint8_t> groupClasses;
    Faction groupFaction = Faction::ALLIANCE;
    std::uint32_t index = 0;

    for (Continent const continent : CONTINENTS)
    {
        std::uint32_t const size = std::min(config.sizes[IndexOf(continent)], MAX_PER_CONTINENT);
        for (std::uint32_t member = 0; member < size; ++member, ++index)
        {
            Slot slot;
            slot.index = index;
            slot.continent = continent;
            slot.group = index / GROUP_SIZE;
            slot.seat = index % GROUP_SIZE;
            slot.role = RoleOfSeat(slot.seat);
            if (slot.seat == 0)
            {
                groupClasses.clear();
                groupFaction = config.factions[IndexOf(continent)];
            }

            std::uint32_t const level = ClampLevel(config.levels[IndexOf(continent)]);
            slot.classId = PickClass(slot.role, level, classUse, groupClasses);
            slot.level = EffectiveLevel(slot.classId, level);
            slot.faction = groupFaction;
            slot.race = PickRace(slot.classId, slot.faction, raceUse);
            slot.gender = index % 2 == 0 ? GENDER_MALE : GENDER_FEMALE;
            slot.name = NameFor(config.namePrefix, index, 0);

            ++classUse[slot.classId];
            ++raceUse[slot.race];
            groupClasses.insert(slot.classId);
            roster.push_back(slot);
        }
    }
    return roster;
}

// The continents whose configured faction is not the one their slots get, because they share a group of five with an earlier
// continent (the group takes the faction of its first seat's continent). Empty for the default settings. The module logs one
// warning per entry.
inline std::vector<Continent> FactionConflicts(RosterConfig const& config)
{
    std::vector<Continent> conflicts;
    for (Slot const& slot : BuildRoster(config))
        if (slot.faction != config.factions[IndexOf(slot.continent)] &&
            std::find(conflicts.begin(), conflicts.end(), slot.continent) == conflicts.end())
            conflicts.push_back(slot.continent);
    return conflicts;
}

// The characters of the squad's accounts matched to roster slots. A character is the one of a slot by the seat saved when it
// was made (stored seat = slot index + 1, 0 = not a squad character), and only while it still fits the slot: the same class and
// race. A roster that changed since leaves such a character stranded: it is never played and never deleted, and its slot is
// missing, so the module can make a new one for it.
struct Character
{
    std::uint32_t guid = 0;
    std::uint32_t storedSeat = 0;
    std::uint8_t classId = 0;
    std::uint8_t race = 0;
};

struct Assignment
{
    std::vector<std::pair<std::uint32_t, std::uint32_t>> members;  // guid, slot index
    std::vector<std::uint32_t> stranded;                           // guids
    std::vector<std::uint32_t> missingSlots;                       // slot indexes with no character
};

inline Assignment AssignCharacters(std::vector<Slot> const& roster, std::vector<Character> const& characters)
{
    Assignment result;
    std::vector<bool> taken(roster.size(), false);
    for (Character const& character : characters)
    {
        std::uint32_t const slot = character.storedSeat ? character.storedSeat - 1 : roster.size();
        if (slot >= roster.size() || taken[slot] || roster[slot].classId != character.classId ||
            roster[slot].race != character.race)
        {
            result.stranded.push_back(character.guid);
            continue;
        }
        taken[slot] = true;
        result.members.emplace_back(character.guid, slot);
    }
    for (std::uint32_t slot = 0; slot < roster.size(); ++slot)
        if (!taken[slot])
            result.missingSlots.push_back(slot);
    return result;
}

// What to do next with an online squad bot that was made at its placed level. Eastern Kingdoms is map 0, which is a real map:
// whether the roster has a target map at all is a separate fact (`hasTargetMap`), never "map id is not 0".
enum class PlacementStep : std::uint8_t
{
    NONE,         // nothing to do now (placed already, no target, too low a level, or busy)
    MARK_PLACED,  // already standing on its continent: remember it
    PLACE         // move it to its continent
};

inline PlacementStep NextPlacementStep(bool alreadyPlaced, bool hasTargetMap, std::uint32_t targetMap, std::uint32_t placedLevel,
                                       std::uint32_t level, std::uint32_t currentMap, bool canBeMovedNow)
{
    if (alreadyPlaced || !hasTargetMap || !placedLevel || level < placedLevel)
        return PlacementStep::NONE;
    if (currentMap == targetMap)
        return PlacementStep::MARK_PLACED;
    return canBeMovedNow ? PlacementStep::PLACE : PlacementStep::NONE;
}

// The bot budget. The squad counts inside the standard pool's target: it reserves its slots first (all of the roster, but never
// more than the target itself) and the random bots fill what is left, so online bots never pass the target. A pool that is
// already above its reduced target (the random selection was restored or made before the squad was switched on) drops the
// surplus once.
inline std::uint32_t SquadReserve(std::uint32_t rosterSize, std::uint32_t poolTarget)
{
    return std::min(rosterSize, poolTarget);
}

inline std::uint32_t RandomPoolTarget(std::uint32_t poolTarget, std::uint32_t reserve)
{
    return poolTarget > reserve ? poolTarget - reserve : 0;
}

inline std::uint32_t SurplusToDrop(std::uint32_t randomSelected, std::uint32_t randomTarget)
{
    return randomSelected > randomTarget ? randomSelected - randomTarget : 0;
}

// True when `name` is `prefix` followed by a number below `count`, the way the bot accounts of a prefix are named. The squad
// refuses an account name a random bot account already has.
inline bool NameIsNumbered(std::string const& name, std::string const& prefix, std::uint32_t count)
{
    if (name.size() <= prefix.size() || name.compare(0, prefix.size(), prefix) != 0)
        return false;
    std::string const digits = name.substr(prefix.size());
    if (digits.size() > 9 || (digits.size() > 1 && digits[0] == '0'))
        return false;
    for (char const c : digits)
        if (!std::isdigit(static_cast<unsigned char>(c)))
            return false;
    return std::stoul(digits) < count;
}

// The faction of a group of the roster (all its slots share it).
inline bool GroupIsOneFaction(std::vector<Slot const*> const& group)
{
    for (Slot const* slot : group)
        if (slot->faction != group.front()->faction)
            return false;
    return true;
}

// The slots of one dungeon group, in seat order.
inline std::vector<Slot const*> GroupSlots(std::vector<Slot> const& roster, std::uint32_t group)
{
    std::vector<Slot const*> slots;
    for (Slot const& slot : roster)
        if (slot.group == group)
            slots.push_back(&slot);
    return slots;
}

// True when the group has a tank, a healer and at least one damage dealer, and no more than five members.
inline bool GroupIsDungeonReady(std::vector<Slot const*> const& group)
{
    if (group.empty() || group.size() > GROUP_SIZE)
        return false;
    bool tank = false;
    bool healer = false;
    bool damage = false;
    for (Slot const* slot : group)
    {
        tank = tank || slot->role == Role::TANK;
        healer = healer || slot->role == Role::HEALER;
        damage = damage || slot->role == Role::DAMAGE;
    }
    return tank && healer && damage;
}

// The longest guild name the game takes, and the names the squad's two guilds get unless the configuration says otherwise.
constexpr std::size_t GUILD_NAME_MAX_LENGTH = 24;
constexpr char const* DEFAULT_HORDE_GUILD = "Bug Squad";
constexpr char const* DEFAULT_ALLIANCE_GUILD = "Bug Squad Alliance";

// A guild name the game takes (the charter name rules: letters and single spaces, 2 to 24 characters, no letter three times
// in a row), or `fallback` when the text is none. Text that is only spaces or has other characters is turned down rather
// than mended, so a typo shows up as the default name.
inline std::string CleanGuildName(std::string const& text, std::string const& fallback)
{
    std::string name;
    bool previousSpace = true;
    for (char const c : text)
    {
        if (c == ' ')
        {
            if (!previousSpace)
                name += c;
            previousSpace = true;
        }
        else if (std::isalpha(static_cast<unsigned char>(c)) && static_cast<unsigned char>(c) < 128)
        {
            name += c;
            previousSpace = false;
        }
        else
            return fallback;
    }
    while (!name.empty() && name.back() == ' ')
        name.pop_back();

    bool valid = name.size() >= 2 && name.size() <= GUILD_NAME_MAX_LENGTH;
    for (std::size_t i = 2; valid && i < name.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(name[i])) == std::tolower(static_cast<unsigned char>(name[i - 1])) &&
            std::tolower(static_cast<unsigned char>(name[i])) == std::tolower(static_cast<unsigned char>(name[i - 2])))
            valid = false;
    return valid ? name : fallback;
}

// The guild of a faction: its name from the configuration, cleaned. The two names must differ (a game has one guild per name),
// so an Alliance name equal to the Horde one (case aside) is replaced by the default Alliance name.
inline std::string GuildNameFor(Faction faction, std::string const& horde, std::string const& alliance)
{
    std::string const hordeName = CleanGuildName(horde, DEFAULT_HORDE_GUILD);
    if (faction == Faction::HORDE)
        return hordeName;

    std::string allianceName = CleanGuildName(alliance, DEFAULT_ALLIANCE_GUILD);
    if (allianceName.size() == hordeName.size() &&
        std::equal(allianceName.begin(), allianceName.end(), hordeName.begin(), [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        }))
        allianceName = DEFAULT_ALLIANCE_GUILD == hordeName ? "Bug Squad Allies" : DEFAULT_ALLIANCE_GUILD;
    return allianceName;
}

inline std::string LowerCase(std::string text)
{
    for (char& c : text)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// The name a slot gets: its first word that is a valid name, not in `usedLower` (names of the game and of the other slots,
// lower case) and not turned down by `rejected` (the game's own name check, which the policy cannot run). The chosen name
// is added to `usedLower`. Empty when every attempt failed.
inline std::string PickName(std::string const& prefix, std::uint32_t slot, std::set<std::string>& usedLower,
                            std::function<bool(std::string const&)> const& rejected = nullptr)
{
    for (std::uint32_t attempt = 0; attempt < NAME_MAX_ATTEMPTS; ++attempt)
    {
        std::string const candidate = NameFor(prefix, slot, attempt);
        if (!IsValidName(prefix, candidate) || usedLower.count(LowerCase(candidate)) || (rejected && rejected(candidate)))
            continue;

        usedLower.insert(LowerCase(candidate));
        return candidate;
    }
    return std::string();
}
}  // namespace BugSquadRosterPolicy

#endif
