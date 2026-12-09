/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * The Bug Squad: a small group of test bots that hunt server bugs. Off by default (AiPlayerbot.BugSquad.Enable = 0). Whether it
 * is on is decided once, at the server start (LoadSettings reads the key one time, and a restart is needed to change it or the
 * roster keys). Off, what is left in the existing code paths is that one read at the start and, at every integration point, one
 * relaxed atomic load, Enabled(), which every function below that other code calls does first, inline: no mutex, no other
 * setting, no list, no database read, no per-bot lookup. No account, character or guild is created while it is off.
 *
 * Phase 1 (this file): the roster and its life.
 *  - The roster comes from src/Utils/BugSquadRosterPolicy.h: per continent a team, every group of five a tank, a healer and
 *    three damage dealers, all classes, names "Bug..." that the client accepts. A group of five is one faction (the realm keeps
 *    the core's two-side group and guild options off), set per continent by AiPlayerbot.BugSquad.Faction.<Continent>; the
 *    default alternates by team (Pandaria Horde, Eastern Kingdoms Alliance, Kalimdor Horde, Northrend and Outland Alliance,
 *    the last two being one group). Races are every race a class may be on its side, worgen, goblin and pandaren included; a
 *    pandaren is made as a Horde or Alliance pandaren (races 26 and 25), never the neutral race 24 that picks a side later.
 *  - The characters live on their own accounts (AiPlayerbot.BugSquad.AccountPrefix + a number, ten characters each), made
 *    by RandomPlayerbotFactory::CreateRandomBots like the other bot accounts, with an e-mail (AccountEmailOf) that marks them as
 *    the squad's: an account without that mark is never used. A character is a squad member by the seat saved
 *    in its own bot event row (squad_seat = roster slot + 1, set when it is made), so a changed roster strands characters
 *    instead of mixing them up, and a squad selection can be told from a random one even while the squad is off.
 *  - The squad accounts are also in the random bot account list, so the bots play with the random-bot strategies; this module
 *    takes them out of everything else a random bot is part of (the random pool, the level managers, groups, the finder,
 *    battleground and arena queues, duels, the auction house, chat, guilds of other bots). IsBugSquadBot is the one test for
 *    that. This departs from the rule "a test bot is outside the random population" in its letter, on purpose: the random bot
 *    AI, its strategies and its movement all key on the account being in the random account list, so a squad account outside
 *    the list would not play like a player at all. What that rule protects, that a test bot is never drawn into a pool, reset,
 *    moved by the random teleport or counted as a random bot, holds through IsBugSquadBot and the pool exclusion instead.
 *  - Budget: the squad counts inside the standard pool's target. Its slots are reserved first (Reserve), the random bots fill
 *    the rest, and a pool that was already above its reduced target drops the surplus once. A squad bot logs in (one per
 *    tick) only while the random bots online, the squad bots online and the logins pending are below the target, so it waits
 *    until a dropped random bot has really gone (one in a fight or a group delays it). Squad bots are selected by
 *    RandomPlayerbotMgr::SelectBugSquad, whose "add" event is renewed well before it could expire.
 *  - Their level is placed once by RandomPlayerbotMgr::RandomizeFirst, with gear of AiPlayerbot.BugSquad.GearQuality and a
 *    purse; the first placement puts the bot on its continent at a level-fit spot. Eastern Kingdoms is map 0: a target map is a
 *    separate fact (TargetMapOf returns whether there is one), never "map id is not 0".
 *  - They join the guild of their faction (AiPlayerbot.BugSquad.GuildName.Horde / .Alliance), each made by the first member of
 *    it that is online. A guild of that name is only adopted when its leader is a squad character of the same faction.
 *  - Switching it off is a restart: the manager forgets every saved selection at each start (PlayerbotAIConfig::Initialize
 *    deletes the "add" rows), the squad accounts are not in the random account list any more, so nobody logs the squad in as
 *    ordinary bots. The accounts, characters and guilds stay where they are.
 *
 * Phase 2 hooks (not written yet):
 *  - Update() ends at a marked spot where the zone placement and the sweep of each team go: pick the zone for the team's
 *    level, move the team there, sweep it, move up. Placement helpers: RandomPlayerbotMgr::PlaceBugSquadBot (a level-fit
 *    spot on the bot's continent), TargetMapOf / PlacedLevelOf / SlotOf (what the roster says about a bot).
 *  - ReportFinding() is the one place a finding is logged: the finished [BUGSQUAD] line of a failed check is built elsewhere
 *    (BugSquadFindingPolicy::FormatLine, src/Utils/BugSquadFindingPolicy.h) and logged as it is, at info level.
 *
 * Settings are AiPlayerbot.BugSquad.* (conf/playerbots.conf.dist). World thread unless said otherwise. The state behind the
 * functions is guarded by one shared mutex: every full lookup holds it shared, a configuration load holds it exclusively.
 */

#ifndef MOD_AWARE_BOTS_BUGSQUAD_H
#define MOD_AWARE_BOTS_BUGSQUAD_H

#include "Define.h"

#include <atomic>
#include <optional>
#include <string>
#include <vector>

class Player;
class RandomPlayerbotFactory;
class WorldSession;

namespace BugSquad
{
    namespace detail
    {
        // AiPlayerbot.BugSquad.Enable as of the last configuration load. Written by the world thread, read by any thread.
        extern std::atomic<bool> gEnabled;

        bool IsAccount(uint32 accountId);
        bool IsBot(Player* player);
        bool IsMember(uint32 guid);
        int SpecRoleOf(Player* bot);
        uint32 PlacedLevelOf(Player* bot);
        std::optional<uint32> TargetMapOf(Player* bot);
        int SlotOf(Player* bot);
        uint32 GearQuality();
        uint32 CopperPerLevel();
        uint32 Reserve(uint32 poolTarget);
        void Update();
        void WithoutSquad(std::vector<Player*>& bots);
    }

    // AiPlayerbot.BugSquad.Enable, as of the last configuration load: the one check of every integration point.
    inline bool Enabled()
    {
        return detail::gEnabled.load(std::memory_order_relaxed);
    }

    // Reads AiPlayerbot.BugSquad.Enable and, only when it is on, the rest of the settings, once: the first call decides and later
    // calls (the .playerbots reload command) change nothing. Called by RandomPlayerbotFactory::CreateRandomBots, before the
    // accounts.
    void LoadSettings();

    // The accounts the roster needs (0 while the squad is off), their names, and the e-mail a squad account is made with.
    uint32 AccountCount();
    std::string AccountNameOf(uint32 accountNumber);
    std::string AccountEmailOf(uint32 accountNumber);

    // A squad account the factory found or made. False when it cannot be used: its name is the name of a random bot account, it
    // was not made for the squad (its e-mail is not AccountEmailOf), or it holds a character that is not a squad character. The
    // factory then leaves it alone.
    bool RegisterAccount(uint32 accountNumber, uint32 accountId);

    // Makes the characters of one squad account whose slots have none yet, in slot order, saves their seats and adds their
    // guids to createdGuids. Returns how many were made.
    uint32 CreateCharacters(RandomPlayerbotFactory& factory, WorldSession* session, uint32 accountId, uint32 accountNumber,
                            std::vector<uint32>& createdGuids);

    // Any thread. All of these answer "no" / "unknown" at once while the squad is off.
    inline bool IsBugSquadAccount(uint32 accountId) { return Enabled() && detail::IsAccount(accountId); }
    inline bool IsBugSquadBot(Player* player) { return Enabled() && detail::IsBot(player); }
    // A character matched to a roster slot (the squad bots the manager selects and logs in).
    inline bool IsMember(uint32 guid) { return Enabled() && detail::IsMember(guid); }

    // The list without the squad, for a pass of the module that works on the bots as a whole.
    inline std::vector<Player*> WithoutSquad(std::vector<Player*> bots)
    {
        if (Enabled())
            detail::WithoutSquad(bots);
        return bots;
    }

    // What the roster says about a squad bot; -1 / 0 / nothing when the roster does not know it (not loaded yet, or the
    // character does not match its slot). SpecRoleOf is a SpecRolePolicy::Role (0 tank, 1 healer, 2 damage).
    inline int SpecRoleOf(Player* bot) { return Enabled() ? detail::SpecRoleOf(bot) : -1; }
    inline uint32 PlacedLevelOf(Player* bot) { return Enabled() ? detail::PlacedLevelOf(bot) : 0; }
    // The map of the bot's continent when the roster has one (Eastern Kingdoms is map 0, which is a map).
    inline std::optional<uint32> TargetMapOf(Player* bot) { return Enabled() ? detail::TargetMapOf(bot) : std::nullopt; }
    // The slot's index in the roster, or -1.
    inline int SlotOf(Player* bot) { return Enabled() ? detail::SlotOf(bot) : -1; }

    // The gear quality (an item quality) and the purse per level (copper) of the placed bots.
    inline uint32 GearQuality() { return Enabled() ? detail::GearQuality() : 0; }
    inline uint32 CopperPerLevel() { return Enabled() ? detail::CopperPerLevel() : 0; }

    // The slots the squad takes out of the standard pool's target (0 while off).
    inline uint32 Reserve(uint32 poolTarget) { return Enabled() ? detail::Reserve(poolTarget) : 0; }

    // True when the bot's event rows say it is a squad character, whether or not the squad is on. For the restoration of saved
    // selections only (RandomPlayerbotMgr::GetBots).
    bool IsMarked(uint32 guid);

    // From RandomPlayerbotMgr::UpdateAIInternal, after the manager has restored its current bots and before it counts the
    // pools. Throttles itself (AiPlayerbot.BugSquad.IntervalSeconds).
    inline void Update()
    {
        if (Enabled())
            detail::Update();
    }

    // The one place a finding is written to the log: the finished [BUGSQUAD] line of one failed check, logged as it is with the
    // playerbots logger at info level.
    void ReportFinding(std::string const& line);
}

#endif
