/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * The Bug Squad (see BugSquad.h): its settings, accounts, characters, roster lookups, guild and placement upkeep.
 */

#include "BugSquad.h"

#include "AccountMgr.h"
#include "BugSquadRosterPolicy.h"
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
#include "WorldSession.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <mutex>
#include <set>
#include <unordered_map>
#include <utility>

namespace
{
    namespace Roster = BugSquadRosterPolicy;

    // The saved marker of a bot that stands on its continent (RandomPlayerbotMgr event rows hold one per bot).
    char const* const EVENT_PLACED = "squad_placed";
    // A marker outlives the eight hours SetValue keeps one: ten years, which fits the column (a signed INT).
    uint32 const STORED_SECONDS = 10u * 365u * 24u * 3600u;
    // A pass adds at most this many members to the guild, so the first pass after a start does not stall the world thread.
    uint32 const GUILD_JOINS_PER_PASS = 5;
    // The roster is read again this often while some character is not matched to its slot.
    time_t const ROSTER_RETRY_SECONDS = 5 * 60;
    uint32 const MIN_INTERVAL_SECONDS = 2;

    struct Settings
    {
        bool enable = false;
        Roster::RosterConfig roster;
        std::string hordeGuildName = Roster::DEFAULT_HORDE_GUILD;
        std::string allianceGuildName = Roster::DEFAULT_ALLIANCE_GUILD;
        std::string accountPrefix = "bugsquad";
        uint32 gearQuality = ITEM_QUALITY_UNCOMMON;
        uint32 copperPerLevel = 20000;
        uint32 intervalSeconds = 10;
    };

    Settings sSettings;
    std::vector<Roster::Slot> sRoster;
    // Account numbers to account ids (0 = not found). Written at start-up and on a configuration reload by the world thread,
    // read by every thread like the other account lists of the module.
    std::vector<uint32> sAccounts;

    std::mutex sLock;
    std::unordered_map<uint32, uint32> sSlotByGuid;  // character low guid -> roster slot
    bool sRosterLoaded = false;
    time_t sNextRosterTry = 0;
    time_t sLastPass = 0;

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
    std::set<std::string> NamesInUse()
    {
        std::set<std::string> used;
        std::string const prefix = Roster::NormalizePrefix(sSettings.roster.namePrefix);
        if (QueryResult result = CharacterDatabase.PQuery("SELECT name FROM characters WHERE name LIKE '%s%%'", prefix.c_str()))
            do
            {
                used.insert(Roster::LowerCase(result->Fetch()[0].GetString()));
            } while (result->NextRow());
        return used;
    }

    // Reads the characters of the squad accounts and matches them to the roster: the k-th character (by guid, which is the
    // order they were made in) of account number a is slot 10a + k, as long as its class and race are the slot's (a roster that
    // changed since the characters were made, a flipped faction for instance, leaves the old characters alone).
    // Callers hold sLock.
    void LoadRosterLocked(time_t now)
    {
        sNextRosterTry = now + ROSTER_RETRY_SECONDS;
        sSlotByGuid.clear();
        for (uint32 number = 0; number < sAccounts.size(); ++number)
        {
            if (!sAccounts[number])
                continue;

            QueryResult result = CharacterDatabase.PQuery("SELECT guid, class, race FROM characters WHERE account = %u ORDER BY guid",
                                                          sAccounts[number]);
            if (!result)
                continue;

            uint32 seat = 0;
            do
            {
                Field* fields = result->Fetch();
                uint32 const slotIndex = number * Roster::CHARACTERS_PER_ACCOUNT + seat++;
                if (slotIndex >= sRoster.size() || sRoster[slotIndex].classId != fields[1].GetUInt8() ||
                    sRoster[slotIndex].race != fields[2].GetUInt8())
                {
                    SF_LOG_ERROR("playerbots", "[SQUAD] character %u of account number %u does not match roster slot %u, it is left alone",
                                 fields[0].GetUInt32(), number, slotIndex);
                    continue;
                }
                sSlotByGuid[fields[0].GetUInt32()] = slotIndex;
            } while (result->NextRow());
        }
        sRosterLoaded = true;
        SF_LOG_INFO("playerbots", "[SQUAD] roster: %u of %u characters matched to their slots", uint32(sSlotByGuid.size()),
                    uint32(sRoster.size()));
    }

    std::vector<std::pair<uint32, uint32>> MembersBySlot()
    {
        std::lock_guard<std::mutex> guard(sLock);
        std::vector<std::pair<uint32, uint32>> members;  // slot, guid
        for (auto const& entry : sSlotByGuid)
            members.emplace_back(entry.second, entry.first);
        std::sort(members.begin(), members.end());
        return members;
    }

    // The guild of one faction: made by the first member of it that is online and has no guild, then every member without one is
    // added. A group is one faction (BugSquadRosterPolicy), so each guild holds whole groups, and the squad is no random-bot
    // guild (BotGuilds leaves it alone), so nobody else is recruited into either.
    void TendGuild(Roster::Faction faction, std::vector<Player*> const& online)
    {
        std::string const name = Roster::GuildNameFor(faction, sSettings.hordeGuildName, sSettings.allianceGuildName);
        TeamId const team = faction == Roster::Faction::HORDE ? TEAM_HORDE : TEAM_ALLIANCE;

        std::vector<Player*> members;
        for (Player* bot : online)
            if (bot->GetTeamId() == team)
                members.push_back(bot);
        if (members.empty())
            return;

        Guild* guild = sGuildMgr->GetGuildByName(name);
        if (!guild)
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
            if (sRandomPlayerbotMgr->GetValue(guid, EVENT_PLACED))
                continue;

            uint32 const level = BugSquad::PlacedLevelOf(bot);
            uint32 const mapId = BugSquad::TargetMapOf(bot);
            if (!level || !mapId || bot->getLevel() < level)
                continue;

            if (bot->GetMapId() == mapId)
            {
                sRandomPlayerbotMgr->SetValueFor(guid, EVENT_PLACED, 1, STORED_SECONDS, "");
                continue;
            }

            if (bot->GetGroup() || bot->IsInCombat() || !bot->IsAlive() || bot->IsBeingTeleported() || bot->InBattleground() ||
                bot->GetMap()->Instanceable())
                continue;

            sRandomPlayerbotMgr->PlaceBugSquadBot(bot);
        }
    }
}  // namespace

bool BugSquad::Enabled()
{
    return sSettings.enable;
}

void BugSquad::LoadSettings()
{
    Settings settings;
    settings.enable = sConfigMgr->GetBoolDefault("AiPlayerbot.BugSquad.Enable", false);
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

    std::lock_guard<std::mutex> guard(sLock);
    sSettings = settings;
    sRoster = settings.enable ? Roster::BuildRoster(settings.roster) : std::vector<Roster::Slot>();
    sAccounts.assign(settings.enable ? Roster::AccountsNeeded(uint32(sRoster.size())) : 0, 0);
    sSlotByGuid.clear();
    sRosterLoaded = false;
    sNextRosterTry = 0;
    sLastPass = 0;
}

uint32 BugSquad::AccountCount()
{
    return sSettings.enable ? uint32(sAccounts.size()) : 0;
}

std::string BugSquad::AccountNameOf(uint32 accountNumber)
{
    return sSettings.accountPrefix + std::to_string(accountNumber);
}

void BugSquad::RegisterAccount(uint32 accountNumber, uint32 accountId)
{
    if (accountNumber < sAccounts.size())
        sAccounts[accountNumber] = accountId;
}

uint32 BugSquad::CreateCharacters(RandomPlayerbotFactory& factory, WorldSession* session, uint32 accountId, uint32 accountNumber,
                                  std::vector<uint32>& createdGuids)
{
    uint32 const firstSlot = accountNumber * Roster::CHARACTERS_PER_ACCOUNT;
    uint32 const existing = AccountMgr::GetCharactersCount(accountId);
    std::set<std::string> used = NamesInUse();
    uint32 made = 0;

    // In roster order, so that the k-th character of the account is always the k-th slot of it (LoadRosterLocked).
    for (uint32 seat = existing; seat < Roster::CHARACTERS_PER_ACCOUNT; ++seat)
    {
        uint32 const slotIndex = firstSlot + seat;
        if (slotIndex >= sRoster.size())
            break;

        Roster::Slot const& slot = sRoster[slotIndex];
        std::string const name = Roster::PickName(sSettings.roster.namePrefix, slot.index, used, NameRefusedByGame);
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

        createdGuids.push_back(lowGuid);
        ++made;
    }
    return made;
}

bool BugSquad::IsBugSquadAccount(uint32 accountId)
{
    return accountId && std::find(sAccounts.begin(), sAccounts.end(), accountId) != sAccounts.end();
}

bool BugSquad::IsBugSquadBot(Player* player)
{
    return player && player->GetSession() && IsBugSquadAccount(player->GetSession()->GetAccountId());
}

std::vector<Player*> BugSquad::WithoutSquad(std::vector<Player*> bots)
{
    if (!sAccounts.empty())
        bots.erase(std::remove_if(bots.begin(), bots.end(), [](Player* bot) { return IsBugSquadBot(bot); }), bots.end());
    return bots;
}

int BugSquad::SlotOf(Player* bot)
{
    if (!bot)
        return -1;

    std::lock_guard<std::mutex> guard(sLock);
    auto const found = sSlotByGuid.find(bot->GetGUIDLow());
    return found != sSlotByGuid.end() ? int(found->second) : -1;
}

int BugSquad::SpecRoleOf(Player* bot)
{
    int const slot = SlotOf(bot);
    // Role order is the order of SpecRolePolicy::Role: tank, healer, damage.
    return slot >= 0 && size_t(slot) < sRoster.size() ? int(sRoster[size_t(slot)].role) : -1;
}

uint32 BugSquad::PlacedLevelOf(Player* bot)
{
    int const slot = SlotOf(bot);
    return slot >= 0 && size_t(slot) < sRoster.size() ? sRoster[size_t(slot)].level : 0;
}

uint32 BugSquad::TargetMapOf(Player* bot)
{
    int const slot = SlotOf(bot);
    return slot >= 0 && size_t(slot) < sRoster.size() ? Roster::MapOf(sRoster[size_t(slot)].continent) : 0;
}

uint32 BugSquad::GearQuality()
{
    return sSettings.gearQuality;
}

uint32 BugSquad::CopperPerLevel()
{
    return sSettings.copperPerLevel;
}

void BugSquad::Update()
{
    if (!sSettings.enable || !sPlayerbotAIConfig->enabled)
        return;

    time_t const now = time(nullptr);
    if (sLastPass && now < sLastPass + time_t(sSettings.intervalSeconds))
        return;
    sLastPass = now;

    {
        std::lock_guard<std::mutex> guard(sLock);
        if (!sRosterLoaded || (sSlotByGuid.size() < sRoster.size() && now >= sNextRosterTry))
            LoadRosterLocked(now);
    }

    // Every roster character is a current bot of the manager, which logs it in and keeps it in, before the pools count.
    std::vector<Player*> online;
    for (auto const& member : MembersBySlot())
    {
        uint32 const guid = member.second;
        sRandomPlayerbotMgr->AddBugSquadBot(guid);
        Player* bot = sRandomPlayerbotMgr->GetPlayerBot(guid);
        if (bot && bot->IsInWorld() && bot->GetSession())
            online.push_back(bot);
    }

    TendGuild(Roster::Faction::HORDE, online);
    TendGuild(Roster::Faction::ALLIANCE, online);
    PlaceStragglers(online);

    // PHASE 2 HOOK: the zone placement and the sweep of each team go here (pick the zone for the team's level, move the team
    // there, sweep it, move up one zone), working on `online` and on SlotOf / TargetMapOf / PlacedLevelOf.
}

void BugSquad::ReportFinding(std::string const& line)
{
    // The line is finished (BugSquadFindingPolicy::FormatLine); the log adds its own time and level.
    SF_LOG_INFO("playerbots", "%s", line.c_str());
}
