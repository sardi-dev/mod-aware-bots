/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * The Bug Squad (see BugSquad.h): its settings, accounts, characters, roster lookups, guilds and placement upkeep.
 */

#include "BugSquad.h"

#include "AccountMgr.h"
#include "BugSquadRosterPolicy.h"
#include "BugSquadZonePolicy.h"
#include "Config.h"
#include "DatabaseEnv.h"
#include "Guild.h"
#include "GuildMgr.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RandomPlayerbotFactory.h"
#include "RandomPlayerbotMgr.h"
#include "TravelMgr.h"
#include "WorldSession.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <ctime>
#include <map>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <unordered_map>
#include <utility>

std::atomic<bool> BugSquad::detail::gEnabled{ false };

namespace
{
    namespace Roster = BugSquadRosterPolicy;

    // The saved marker of a bot that stands on its continent (RandomPlayerbotMgr event rows hold one per bot).
    char const* const EVENT_PLACED = "squad_placed";
    // The saved seat of a squad character: its roster slot + 1. Durable, so a squad character is known as one even when the
    // squad is switched off, and so a changed roster strands characters instead of renumbering them.
    char const* const EVENT_SEAT = "squad_seat";
    // A marker outlives the eight hours SetValue keeps one: ten years, which fits the column (a signed INT).
    uint32 const STORED_SECONDS = 10u * 365u * 24u * 3600u;
    // A pass adds at most this many members to the guild, so the first pass after a start does not stall the world thread.
    uint32 const GUILD_JOINS_PER_PASS = 5;
    // The roster is read again this often while some character is not matched to its slot.
    time_t const ROSTER_RETRY_SECONDS = 5 * 60;
    uint32 const MIN_INTERVAL_SECONDS = 2;

    struct Settings
    {
        Roster::RosterConfig roster;
        std::string hordeGuildName = Roster::DEFAULT_HORDE_GUILD;
        std::string allianceGuildName = Roster::DEFAULT_ALLIANCE_GUILD;
        std::string accountPrefix = "bugsquad";
        uint32 gearQuality = ITEM_QUALITY_UNCOMMON;
        uint32 copperPerLevel = 20000;
        uint32 intervalSeconds = 10;
        uint32 zoneCapSeconds = 3600;
    };

    // Everything the squad knows. Written under the exclusive lock (a configuration load, the registration of an account, a
    // roster read), read under the shared lock for the whole of a lookup, so no reader sees a half-replaced list.
    struct State
    {
        Settings settings;
        std::vector<Roster::Slot> roster;
        std::vector<uint32> accounts;                       // account number -> account id (0 = not usable)
        std::unordered_map<uint32, uint32> slotByGuid;      // character low guid -> roster slot
        bool rosterLoaded = false;
        time_t nextRosterTry = 0;
    };

    std::shared_mutex sLock;
    State sState;
    // Only the world thread touches these two.
    time_t sLastPass = 0;
    std::set<std::string> sGuildConflictsLogged;
    std::array<time_t, Roster::CONTINENT_COUNT> sZonePresentSince = {};
    // When each squad bot was first seen outside its team's zone. Quest trips cross zone borders all the time (a hand-in in
    // the next zone, a flight), so a bot is only brought back after it has stayed out for ZONE_RETURN_GRACE_SECONDS.
    std::map<uint32, time_t> sOutsideZoneSince;
    constexpr time_t ZONE_RETURN_GRACE_SECONDS = 300;

    std::string KeyOf(char const* group, Roster::Continent continent)
    {
        return std::string("AiPlayerbot.BugSquad.") + group + Roster::NameOf(continent);
    }

    std::string CleanAccountPrefix(std::string const& prefix)
    {
        std::string out;
        for (char const c : prefix)
            if (std::isalnum(static_cast<unsigned char>(c)) && static_cast<unsigned char>(c) < 128)
                out += char(std::tolower(static_cast<unsigned char>(c)));
        return out.empty() ? std::string("bugsquad") : out.substr(0, 12);
    }

    // The game's own name rules and the characters that exist, which the pure policy cannot see.
    bool NameRefusedByGame(std::string const& name)
    {
        if (ObjectMgr::CheckPlayerName(name) != ResponseCodes::CHAR_NAME_SUCCESS)
            return true;

        CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_SEL_CHECK_NAME);
        stmt->setString(0, name);
        PreparedQueryResult found = CharacterDatabase.Query(stmt);
        return bool(found);
    }

    // Lower case names that start with the prefix, so a new name never repeats an existing one.
    std::set<std::string> NamesInUse(std::string const& namePrefix)
    {
        std::set<std::string> used;
        std::string const prefix = Roster::NormalizePrefix(namePrefix);
        if (QueryResult result = CharacterDatabase.PQuery("SELECT name FROM characters WHERE name LIKE '%s%%'", prefix.c_str()))
            do
            {
                used.insert(Roster::LowerCase(result->Fetch()[0].GetString()));
            } while (result->NextRow());
        return used;
    }

    State Snapshot()
    {
        std::shared_lock<std::shared_mutex> guard(sLock);
        return sState;
    }

    // The characters of one account with the seat they were saved with.
    std::vector<Roster::Character> CharactersOf(uint32 accountId)
    {
        std::vector<Roster::Character> characters;
        if (QueryResult result = CharacterDatabase.PQuery("SELECT guid, class, race FROM characters WHERE account = %u ORDER BY guid", accountId))
            do
            {
                Field* fields = result->Fetch();
                Roster::Character character;
                character.guid = fields[0].GetUInt32();
                character.classId = fields[1].GetUInt8();
                character.race = fields[2].GetUInt8();
                character.storedSeat = sRandomPlayerbotMgr->GetValue(character.guid, EVENT_SEAT);
                characters.push_back(character);
            } while (result->NextRow());
        return characters;
    }

    // Reads the characters of the squad accounts and matches them to the roster by their saved seats. Stranded characters are
    // logged and left alone; the manager lets go of any squad selection that is no longer a member.
    void LoadRoster(time_t now)
    {
        State const state = Snapshot();
        std::vector<Roster::Character> characters;
        for (uint32 const accountId : state.accounts)
            if (accountId)
            {
                std::vector<Roster::Character> const some = CharactersOf(accountId);
                characters.insert(characters.end(), some.begin(), some.end());
            }

        Roster::Assignment const assignment = Roster::AssignCharacters(state.roster, characters);
        for (uint32 const guid : assignment.stranded)
            SF_LOG_ERROR("playerbots", "[SQUAD] character %u no longer fits a roster slot, it is left alone (delete it to have its slot made again)", guid);

        std::unordered_map<uint32, uint32> members;
        for (auto const& member : assignment.members)
            members[member.first] = member.second;
        std::set<uint32> memberGuids;
        for (auto const& member : assignment.members)
            memberGuids.insert(member.first);

        {
            std::unique_lock<std::shared_mutex> guard(sLock);
            sState.slotByGuid = std::move(members);
            sState.rosterLoaded = true;
            sState.nextRosterTry = now + ROSTER_RETRY_SECONDS;
        }
        SF_LOG_INFO("playerbots", "[SQUAD] roster: %u of %u characters matched to their slots", uint32(assignment.members.size()),
                    uint32(state.roster.size()));
        sRandomPlayerbotMgr->ReleaseBugSquad(memberGuids);
    }

    // The members by slot, with their guids.
    std::vector<std::pair<uint32, uint32>> MembersBySlot()
    {
        std::shared_lock<std::shared_mutex> guard(sLock);
        std::vector<std::pair<uint32, uint32>> members;  // slot, guid
        for (auto const& entry : sState.slotByGuid)
            members.emplace_back(entry.second, entry.first);
        std::sort(members.begin(), members.end());
        return members;
    }

    // The faction of the roster slot a character holds, if it holds one.
    bool FactionOfMember(uint32 guid, Roster::Faction& faction)
    {
        std::shared_lock<std::shared_mutex> guard(sLock);
        auto const found = sState.slotByGuid.find(guid);
        if (found == sState.slotByGuid.end() || found->second >= sState.roster.size())
            return false;
        faction = sState.roster[found->second].faction;
        return true;
    }

    // The guild of one faction: made by the first member of it that is online and has no guild, then every member without one is
    // added. A group is one faction (BugSquadRosterPolicy), so each guild holds whole groups, and the squad is no random-bot
    // guild (BotGuilds leaves it alone), so nobody else is recruited into either. A guild that already has the name is only
    // adopted when its leader is a squad character of the same faction; any other is a conflict, logged once, and nobody joins.
    void TendGuild(Settings const& settings, Roster::Faction faction, std::vector<Player*> const& online)
    {
        std::string const name = Roster::GuildNameFor(faction, settings.hordeGuildName, settings.allianceGuildName);
        TeamId const team = faction == Roster::Faction::HORDE ? TEAM_HORDE : TEAM_ALLIANCE;

        std::vector<Player*> members;
        for (Player* bot : online)
            if (bot->GetTeamId() == team)
                members.push_back(bot);
        if (members.empty())
            return;

        Guild* guild = sGuildMgr->GetGuildByName(name);
        if (guild)
        {
            Roster::Faction leaderFaction = Roster::Faction::ALLIANCE;
            if (!FactionOfMember(GUID_LOPART(guild->GetLeaderGUID()), leaderFaction) || leaderFaction != faction)
            {
                if (sGuildConflictsLogged.insert(name).second)
                    SF_LOG_ERROR("playerbots", "[SQUAD] a guild named <%s> exists and is not led by a squad character of that faction, "
                                 "the squad does not join it (rename it or change AiPlayerbot.BugSquad.GuildName.*)", name.c_str());
                return;
            }
        }
        else
        {
            for (Player* candidate : members)
            {
                if (candidate->GetGuildId() || candidate->GetGuildIdInvited())
                    continue;

                Guild* created = new Guild();
                if (!created->Create(candidate, name))
                {
                    delete created;
                    return;
                }
                sGuildMgr->AddGuild(created);
                SF_LOG_INFO("playerbots", "[SQUAD] %s founds <%s>", candidate->GetName().c_str(), name.c_str());
                guild = created;
                break;
            }
            if (!guild)
                return;
        }

        uint32 joins = 0;
        for (Player* bot : members)
        {
            if (joins >= GUILD_JOINS_PER_PASS)
                break;
            if (bot->GetGuildId() || bot->GetGuildIdInvited())
                continue;
            if (guild->AddMember(bot->GetGUID()))
                ++joins;
        }
    }

    // A bot that has its placed level but is not on its continent yet (the first placement was refused, for instance because a
    // player was near) is placed again; once it stands on the continent the marker is saved and the bot is left to phase 2.
    void PlaceStragglers(std::vector<Player*> const& online)
    {
        for (Player* bot : online)
        {
            uint32 const guid = bot->GetGUIDLow();
            std::optional<uint32> const targetMap = BugSquad::TargetMapOf(bot);
            Map* map = bot->GetMap();
            bool const canBeMoved = map && !map->Instanceable() && !bot->GetGroup() && !bot->IsInCombat() && bot->IsAlive() &&
                !bot->IsBeingTeleported() && !bot->InBattleground();

            switch (Roster::NextPlacementStep(sRandomPlayerbotMgr->GetValue(guid, EVENT_PLACED) != 0, targetMap.has_value(),
                                              targetMap.value_or(0), BugSquad::PlacedLevelOf(bot), bot->getLevel(),
                                              bot->GetMapId(), canBeMoved))
            {
                case Roster::PlacementStep::NONE:
                    break;
                case Roster::PlacementStep::MARK_PLACED:
                    sRandomPlayerbotMgr->SetValueFor(guid, EVENT_PLACED, 1, STORED_SECONDS, "");
                    break;
                case Roster::PlacementStep::PLACE:
                    sRandomPlayerbotMgr->PlaceBugSquadBot(bot);
                    break;
            }
        }
    }

    void SweepZones(Settings const& settings, std::vector<Player*> const& online, time_t now)
    {
        namespace ZonePolicy = BugSquadZonePolicy;
        State const state = Snapshot();
        auto const members = MembersBySlot();
        for (Roster::Continent const continent : Roster::CONTINENTS)
        {
            size_t const team = Roster::IndexOf(continent);
            std::vector<Player*> bots;
            uint32 anchor = 0, expected = 0;
            for (Roster::Slot const& slot : state.roster)
                if (slot.continent == continent)
                {
                    ++expected;
                    auto const member = std::find_if(members.begin(), members.end(), [&](auto const& m) { return m.first == slot.index; });
                    if (member == members.end())
                        continue;
                    if (!anchor)
                        anchor = member->second;
                    for (Player* bot : online)
                        if (bot->GetGUIDLow() == member->second && bot->getLevel() >= slot.level &&
                            sRandomPlayerbotMgr->GetValue(member->second, EVENT_PLACED))
                            bots.push_back(bot);
                }
            if (!anchor || bots.size() != expected || bots.empty())
            {
                sZonePresentSince[team] = 0;
                continue;
            }

            uint32 const map = Roster::MapOf(continent);
            std::vector<uint32> levels;
            for (Player* bot : bots)
                levels.push_back(bot->getLevel());
            std::vector<ZonePolicy::Zone> zones;
            for (auto const& entry : sTravelMgr.GetZoneLevelBrackets())
            {
                bool allowed = true;
                for (auto const& farm : sRandomPlayerbotMgr->GetFarmCacheData())
                    if (farm.zone_id == entry.first && (farm.map_id != map || farm.zone_type != 0 ||
                        farm.team_disabled == bots.front()->GetTeam()))
                    { allowed = false; break; }
                if (allowed)
                    zones.push_back({entry.first, map, entry.second.low, entry.second.high});
            }

            std::set<uint32> covered;
            for (auto const& zone : zones)
                if (sRandomPlayerbotMgr->GetValue(anchor, "squad_done_" + std::to_string(zone.id)))
                    covered.insert(zone.id);
            uint32 current = sRandomPlayerbotMgr->GetValue(anchor, "squad_zone");
            auto const old = std::find_if(zones.begin(), zones.end(), [&](auto const& zone) { return zone.id == current; });
            if (current && old == zones.end())
            {
                sZonePresentSince[team] = 0;
                continue;
            }
            bool present = current && !covered.count(current);
            for (Player* bot : bots)
                present = present && bot->GetMapId() == map && bot->GetZoneId() == current && !bot->IsBeingTeleported();
            uint32 elapsed = sRandomPlayerbotMgr->GetValue(anchor, "squad_zone_time");
            if (present && sZonePresentSince[team] && now > sZonePresentSince[team])
            {
                uint32 const delta = uint32(std::min<time_t>(now - sZonePresentSince[team], settings.intervalSeconds));
                elapsed = std::min(settings.zoneCapSeconds, elapsed + std::min(delta, settings.zoneCapSeconds - std::min(elapsed, settings.zoneCapSeconds)));
                sRandomPlayerbotMgr->SetValueFor(anchor, "squad_zone_time", elapsed, STORED_SECONDS, "");
            }
            sZonePresentSince[team] = present ? now : 0;
            if (present && ZonePolicy::Done(elapsed, 0, settings.zoneCapSeconds, false, false))
            {
                sRandomPlayerbotMgr->SetValueFor(anchor, "squad_done_" + std::to_string(current), 1, STORED_SECONDS, "");
                covered.insert(current);
                sZonePresentSince[team] = 0;
                SF_LOG_INFO("playerbots", "[BUGSQUAD] kind=zone team=%s map=%u zone=%u status=timeout seconds=%u",
                            Roster::NameOf(continent), map, current, elapsed);
            }
            if (!current || covered.count(current))
            {
                // Only offer zones for which every member has a cached, dry landing point at their own level.
                std::set<uint32> sharedSpots;
                bool first = true;
                for (Player* bot : bots)
                {
                    auto const& locs = sTravelMgr.GetLocsPerLevelCache(uint8(bot->getLevel()));
                    auto const& terrain = sTravelMgr.GetLocTerrainPerLevelCache(uint8(bot->getLevel()));
                    std::set<uint32> spots;
                    for (size_t i = 0; i < locs.size() && i < terrain.size(); ++i)
                        if (locs[i].GetMapId() == map && terrain[i].zoneId && !terrain[i].inWater)
                            spots.insert(terrain[i].zoneId);
                    if (first)
                    {
                        sharedSpots = std::move(spots);
                        first = false;
                    }
                    else
                    {
                        for (auto it = sharedSpots.begin(); it != sharedSpots.end(); )
                            if (!spots.count(*it))
                                it = sharedSpots.erase(it);
                            else
                                ++it;
                    }
                }
                std::vector<ZonePolicy::Zone> reachable;
                for (auto const& zone : zones)
                    if (sharedSpots.count(zone.id))
                        reachable.push_back(zone);
                std::optional<ZonePolicy::Zone> previous;
                if (current)
                    previous = *old;
                auto const next = ZonePolicy::Choose(reachable, map, levels, covered, previous);
                if (next)
                {
                    current = next->id;
                    sRandomPlayerbotMgr->SetValueFor(anchor, "squad_zone_time", 0, 0, "");
                    sRandomPlayerbotMgr->SetValueFor(anchor, "squad_zone", current, STORED_SECONDS, "");
                    sZonePresentSince[team] = 0;
                    SF_LOG_INFO("playerbots", "[BUGSQUAD] kind=zone team=%s map=%u zone=%u status=started",
                                Roster::NameOf(continent), map, current);
                }
                else
                    continue;
            }
            for (Player* bot : bots)
            {
                if (bot->GetMapId() == map && bot->GetZoneId() == current)
                {
                    sOutsideZoneSince.erase(bot->GetGUIDLow());
                    continue;
                }
                auto const since = sOutsideZoneSince.try_emplace(bot->GetGUIDLow(), now).first->second;
                Map* botMap = bot->GetMap();
                if (now - since >= ZONE_RETURN_GRACE_SECONDS && botMap && !botMap->Instanceable() && !bot->GetGroup() &&
                    !bot->IsInCombat() && bot->IsAlive() && !bot->IsInFlight() && !bot->IsBeingTeleported() &&
                    !bot->InBattleground() && sRandomPlayerbotMgr->PlaceBugSquadBotInZone(bot, current))
                    sOutsideZoneSince.erase(bot->GetGUIDLow());
            }
        }
    }

}  // namespace

void BugSquad::LoadSettings()
{
    // The squad is decided once, at the first load (the server start): a later load (the .playerbots reload command) keeps what
    // the start decided, so switching it on or off, and changing its roster, takes a restart. Off, this one read at the start is
    // all that ever happens.
    static bool decided = false;
    if (decided)
        return;
    decided = true;

    if (!sConfigMgr->GetBoolDefault("AiPlayerbot.BugSquad.Enable", false))
        return;

    Settings settings;
    Roster::RosterConfig const defaults;
    for (Roster::Continent const continent : Roster::CONTINENTS)
    {
        size_t const i = Roster::IndexOf(continent);
        settings.roster.sizes[i] = Roster::ClampSize(sConfigMgr->GetIntDefault(KeyOf("Size.", continent).c_str(), int(defaults.sizes[i])));
        settings.roster.levels[i] =
            Roster::ClampLevel(sConfigMgr->GetIntDefault(KeyOf("Levels.", continent).c_str(), int(defaults.levels[i])));
        settings.roster.factions[i] = Roster::ParseFaction(
            sConfigMgr->GetStringDefault(KeyOf("Faction.", continent).c_str(), Roster::FactionName(defaults.factions[i])),
            defaults.factions[i]);
    }
    settings.roster.namePrefix = Roster::NormalizePrefix(sConfigMgr->GetStringDefault("AiPlayerbot.BugSquad.NamePrefix", "Bug"));
    settings.accountPrefix = CleanAccountPrefix(sConfigMgr->GetStringDefault("AiPlayerbot.BugSquad.AccountPrefix", "bugsquad"));
    settings.hordeGuildName = Roster::CleanGuildName(
        sConfigMgr->GetStringDefault("AiPlayerbot.BugSquad.GuildName.Horde", Roster::DEFAULT_HORDE_GUILD), Roster::DEFAULT_HORDE_GUILD);
    settings.allianceGuildName = Roster::CleanGuildName(
        sConfigMgr->GetStringDefault("AiPlayerbot.BugSquad.GuildName.Alliance", Roster::DEFAULT_ALLIANCE_GUILD),
        Roster::DEFAULT_ALLIANCE_GUILD);
    settings.gearQuality = uint32(std::max(0, sConfigMgr->GetIntDefault("AiPlayerbot.BugSquad.GearQuality", int(ITEM_QUALITY_UNCOMMON))));
    settings.copperPerLevel = uint32(std::max(0, sConfigMgr->GetIntDefault("AiPlayerbot.BugSquad.CopperPerLevel", 20000)));
    settings.intervalSeconds =
        uint32(std::max<int>(MIN_INTERVAL_SECONDS, sConfigMgr->GetIntDefault("AiPlayerbot.BugSquad.IntervalSeconds", 10)));

    settings.zoneCapSeconds = uint32(std::max(60, sConfigMgr->GetIntDefault("AiPlayerbot.BugSquad.ZoneCapSeconds", 3600)));

    std::vector<Roster::Slot> roster = Roster::BuildRoster(settings.roster);
    // A continent that shares a group of five with an earlier continent cannot have its own faction: its key is refused and the
    // group's first continent decides (BugSquadRosterPolicy.h), so the setting kept is the one that applies.
    for (Roster::Continent const continent : Roster::FactionConflicts(settings.roster))
        for (Roster::Slot const& slot : roster)
            if (slot.continent == continent)
            {
                SF_LOG_ERROR("playerbots", "[SQUAD] AiPlayerbot.BugSquad.Faction.%s is refused: %s shares a group of five with an earlier "
                             "continent, so it is %s like that continent", Roster::NameOf(continent), Roster::NameOf(continent),
                             Roster::FactionName(slot.faction));
                settings.roster.factions[Roster::IndexOf(continent)] = slot.faction;
                break;
            }

    uint32 const accountCount = Roster::AccountsNeeded(uint32(roster.size()));

    {
        std::unique_lock<std::shared_mutex> guard(sLock);
        sState.settings = settings;
        sState.roster = std::move(roster);
        sState.accounts.resize(accountCount, 0);
        sState.rosterLoaded = false;
        sState.nextRosterTry = 0;
    }
    sLastPass = 0;
    detail::gEnabled.store(true, std::memory_order_relaxed);
}

uint32 BugSquad::AccountCount()
{
    if (!Enabled())
        return 0;

    std::shared_lock<std::shared_mutex> guard(sLock);
    return uint32(sState.accounts.size());
}

std::string BugSquad::AccountNameOf(uint32 accountNumber)
{
    std::shared_lock<std::shared_mutex> guard(sLock);
    return sState.settings.accountPrefix + std::to_string(accountNumber);
}

std::string BugSquad::AccountEmailOf(uint32 accountNumber)
{
    // The mark that an account was made for the squad: the account's e-mail, which only this module writes (a name alone can
    // belong to anyone).
    return Roster::LowerCase(AccountNameOf(accountNumber)) + "@bugsquad.invalid";
}

bool BugSquad::RegisterAccount(uint32 accountNumber, uint32 accountId)
{
    if (!Enabled())
        return false;

    std::string const name = AccountNameOf(accountNumber);
    if (Roster::NameIsNumbered(name, sPlayerbotAIConfig->randomBotAccountPrefix, sPlayerbotAIConfig->randomBotAccountCount) ||
        Roster::NameIsNumbered(name, sPlayerbotAIConfig->higherBatchAccountPrefix, sPlayerbotAIConfig->higherBatchAccountCount))
    {
        SF_LOG_ERROR("playerbots", "[SQUAD] account %s is also a random bot account, the squad does not use it (change "
                     "AiPlayerbot.BugSquad.AccountPrefix)", name.c_str());
        return false;
    }

    // Ownership: only an account made for the squad (its e-mail says so) is used, whether or not it holds characters yet. An
    // account of that name that somebody else made is left alone.
    QueryResult owner = LoginDatabase.PQuery("SELECT email FROM account WHERE id = %u", accountId);
    if (!owner || Roster::LowerCase(owner->Fetch()[0].GetString()) != AccountEmailOf(accountNumber))
    {
        SF_LOG_ERROR("playerbots", "[SQUAD] account %s exists but was not made for the squad, so the squad does not use it (change "
                     "AiPlayerbot.BugSquad.AccountPrefix)", name.c_str());
        return false;
    }

    for (Roster::Character const& character : CharactersOf(accountId))
        if (!character.storedSeat)
        {
            SF_LOG_ERROR("playerbots", "[SQUAD] account %s holds character %u, which is not a squad character, so the squad does not "
                         "use the account (change AiPlayerbot.BugSquad.AccountPrefix)", name.c_str(), character.guid);
            return false;
        }

    std::unique_lock<std::shared_mutex> guard(sLock);
    if (accountNumber >= sState.accounts.size())
        return false;
    sState.accounts[accountNumber] = accountId;
    return true;
}

uint32 BugSquad::CreateCharacters(RandomPlayerbotFactory& factory, WorldSession* session, uint32 accountId, uint32 accountNumber,
                                  std::vector<uint32>& createdGuids)
{
    State const state = Snapshot();
    uint32 const firstSlot = accountNumber * Roster::CHARACTERS_PER_ACCOUNT;
    uint32 const lastSlot = firstSlot + Roster::CHARACTERS_PER_ACCOUNT;

    std::vector<Roster::Character> const characters = CharactersOf(accountId);
    Roster::Assignment const assignment = Roster::AssignCharacters(state.roster, characters);
    for (uint32 const guid : assignment.stranded)
        SF_LOG_ERROR("playerbots", "[SQUAD] character %u of account number %u no longer fits a roster slot, it is left alone", guid,
                     accountNumber);

    std::set<std::string> used = NamesInUse(state.settings.roster.namePrefix);
    uint32 room = Roster::CHARACTERS_PER_ACCOUNT > characters.size() ? Roster::CHARACTERS_PER_ACCOUNT - uint32(characters.size()) : 0;
    uint32 made = 0;

    // Only the slots of this account that have no character yet (a slot another account's characters hold is not made again).
    for (uint32 const slotIndex : assignment.missingSlots)
    {
        if (slotIndex < firstSlot || slotIndex >= lastSlot)
            continue;
        if (!room)
        {
            SF_LOG_ERROR("playerbots", "[SQUAD] account number %u is full of characters that no longer fit, slot %u is not made", accountNumber,
                         slotIndex);
            break;
        }

        Roster::Slot const& slot = state.roster[slotIndex];
        std::string const name = Roster::PickName(state.settings.roster.namePrefix, slot.index, used, NameRefusedByGame);
        if (name.empty())
        {
            SF_LOG_ERROR("playerbots", "[SQUAD] no free name for slot %u, the rest of account number %u is not made", slotIndex,
                         accountNumber);
            break;
        }

        uint32 const lowGuid = factory.CreateBotCharacter(session, Classes(slot.classId), slot.race, slot.gender, name);
        if (!lowGuid)
        {
            SF_LOG_ERROR("playerbots", "[SQUAD] character %s (slot %u) could not be made, the rest of account number %u is not made",
                         name.c_str(), slotIndex, accountNumber);
            break;
        }

        // The seat is what makes it a squad character from now on, so it is saved at once.
        sRandomPlayerbotMgr->SetValueFor(lowGuid, EVENT_SEAT, slotIndex + 1, STORED_SECONDS, "");
        createdGuids.push_back(lowGuid);
        --room;
        ++made;
    }
    return made;
}

bool BugSquad::IsMarked(uint32 guid)
{
    return sRandomPlayerbotMgr->GetValue(guid, EVENT_SEAT) != 0;
}

bool BugSquad::detail::IsAccount(uint32 accountId)
{
    if (!accountId)
        return false;

    std::shared_lock<std::shared_mutex> guard(sLock);
    return std::find(sState.accounts.begin(), sState.accounts.end(), accountId) != sState.accounts.end();
}

bool BugSquad::detail::IsBot(Player* player)
{
    return player && player->GetSession() && IsAccount(player->GetSession()->GetAccountId());
}

bool BugSquad::detail::IsMember(uint32 guid)
{
    std::shared_lock<std::shared_mutex> guard(sLock);
    return sState.slotByGuid.count(guid) != 0;
}

void BugSquad::detail::WithoutSquad(std::vector<Player*>& bots)
{
    bots.erase(std::remove_if(bots.begin(), bots.end(), [](Player* bot) { return IsBot(bot); }), bots.end());
}

int BugSquad::detail::SlotOf(Player* bot)
{
    if (!bot)
        return -1;

    std::shared_lock<std::shared_mutex> guard(sLock);
    auto const found = sState.slotByGuid.find(bot->GetGUIDLow());
    return found != sState.slotByGuid.end() ? int(found->second) : -1;
}

int BugSquad::detail::SpecRoleOf(Player* bot)
{
    if (!bot)
        return -1;

    std::shared_lock<std::shared_mutex> guard(sLock);
    auto const found = sState.slotByGuid.find(bot->GetGUIDLow());
    // Role order is the order of SpecRolePolicy::Role: tank, healer, damage.
    return found != sState.slotByGuid.end() && found->second < sState.roster.size() ? int(sState.roster[found->second].role) : -1;
}

uint32 BugSquad::detail::PlacedLevelOf(Player* bot)
{
    if (!bot)
        return 0;

    std::shared_lock<std::shared_mutex> guard(sLock);
    auto const found = sState.slotByGuid.find(bot->GetGUIDLow());
    return found != sState.slotByGuid.end() && found->second < sState.roster.size() ? sState.roster[found->second].level : 0;
}

std::optional<uint32> BugSquad::detail::TargetMapOf(Player* bot)
{
    if (!bot)
        return std::nullopt;

    std::shared_lock<std::shared_mutex> guard(sLock);
    auto const found = sState.slotByGuid.find(bot->GetGUIDLow());
    if (found == sState.slotByGuid.end() || found->second >= sState.roster.size())
        return std::nullopt;
    return Roster::MapOf(sState.roster[found->second].continent);
}

uint32 BugSquad::detail::GearQuality()
{
    std::shared_lock<std::shared_mutex> guard(sLock);
    return sState.settings.gearQuality;
}

uint32 BugSquad::detail::CopperPerLevel()
{
    std::shared_lock<std::shared_mutex> guard(sLock);
    return sState.settings.copperPerLevel;
}

uint32 BugSquad::detail::Reserve(uint32 poolTarget)
{
    std::shared_lock<std::shared_mutex> guard(sLock);
    return Roster::SquadReserve(uint32(sState.roster.size()), poolTarget);
}

void BugSquad::detail::Update()
{
    if (!sPlayerbotAIConfig->enabled)
        return;

    time_t const now = time(nullptr);
    Settings settings;
    bool needRoster = false;
    uint32 rosterSize = 0;
    {
        std::shared_lock<std::shared_mutex> guard(sLock);
        settings = sState.settings;
        rosterSize = uint32(sState.roster.size());
        needRoster = !sState.rosterLoaded || (sState.slotByGuid.size() < rosterSize && now >= sState.nextRosterTry);
    }
    if (sLastPass && now < sLastPass + time_t(settings.intervalSeconds))
        return;
    sLastPass = now;

    if (needRoster)
        LoadRoster(now);

    // The squad's slots are the first of the standard pool's target; the members by slot are selected up to them, so the
    // random bots fill the rest and online bots never pass the target.
    uint32 const reserve = Roster::SquadReserve(rosterSize, sRandomPlayerbotMgr->GetValue(0u, "bot_count"));
    std::vector<uint32> selected;
    for (auto const& member : MembersBySlot())
    {
        if (selected.size() >= reserve)
            break;
        selected.push_back(member.second);
    }
    sRandomPlayerbotMgr->SelectBugSquad(selected);

    std::vector<Player*> online;
    for (uint32 const guid : selected)
    {
        Player* bot = sRandomPlayerbotMgr->GetPlayerBot(guid);
        if (bot && bot->IsInWorld() && bot->GetSession())
            online.push_back(bot);
    }

    TendGuild(settings, Roster::Faction::HORDE, online);
    TendGuild(settings, Roster::Faction::ALLIANCE, online);
    PlaceStragglers(online);

    SweepZones(settings, online, now);
}

void BugSquad::ReportFinding(std::string const& line)
{
    // The line is finished (BugSquadFindingPolicy::FormatLine); the log adds its own time and level.
    SF_LOG_INFO("playerbots", "%s", line.c_str());
}
