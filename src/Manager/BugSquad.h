/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * The Bug Squad (design decision 0038): a small group of test bots that hunt server bugs. Off by default
 * (AiPlayerbot.BugSquad.Enable = 0): with it off nothing here runs and no account, character or guild is created.
 *
 * Phase 1 (this file): the roster and its life.
 *  - The roster comes from src/Utils/BugSquadRosterPolicy.h: per continent a team, every group of five a tank, a healer and
 *    three damage dealers, all classes, names "Bug..." that the client accepts. A group of five is one faction (the realm keeps
 *    the core's two-side group and guild options off), set per continent by AiPlayerbot.BugSquad.Faction.<Continent>; the
 *    default alternates by team (Pandaria Horde, Eastern Kingdoms Alliance, Kalimdor Horde, Northrend and Outland Alliance,
 *    the last two being one group). Races are every race a class may be on its side, worgen, goblin and pandaren included; a
 *    pandaren is made as a Horde or Alliance pandaren (races 26 and 25), never the neutral race 24 that picks a side later.
 *  - The characters live on their own accounts (AiPlayerbot.BugSquad.AccountPrefix + a number, ten characters each), made
 *    by RandomPlayerbotFactory::CreateRandomBots like the other bot accounts. Like the higher batch (decision 0025) the
 *    accounts are also in the random bot account list, so the bots play with the random-bot strategies; this module takes
 *    them out of everything else a random bot is part of (the random pool, the level managers, groups, the finder,
 *    battleground and arena queues, duels, the auction house, chat, guilds of other bots). IsBugSquadBot is the one test for
 *    that.
 *    This departs from the wording of decision 0035 ("outside the random population"), on purpose: the random bot AI, its
 *    strategies and its movement all key on the account being in the random account list (IsInRandomAccountList), so a squad
 *    account outside the list would not play like a player at all. What decision 0035 protects, a test bot is never part of
 *    the random population (it is never drawn into a pool, reset, moved by the random teleport, counted as a random bot's
 *    social partner or shown to players as one), holds through IsBugSquadBot and the pool exclusion instead.
 *  - They are always on and count inside the bot budget: Update() puts every roster character into the manager's current
 *    bots before the pool is filled, so the random bots fill the rest of AiPlayerbot.MinRandomBots..MaxRandomBots.
 *  - Their level is placed (a test bot, decision 0035), once, by RandomPlayerbotMgr::RandomizeFirst, with gear of
 *    AiPlayerbot.BugSquad.GearQuality and a purse; the first placement puts the bot on its continent at a level-fit spot.
 *  - They join the guild of their faction (AiPlayerbot.BugSquad.GuildName.Horde / .Alliance, two guilds), each made by the
 *    first member of it that is online.
 *
 * Phase 2 hooks (not written yet):
 *  - Update() ends at a marked spot where the zone placement and the sweep of each team go: pick the zone for the team's
 *    level, move the team there, sweep it, move up. Placement helpers: RandomPlayerbotMgr::PlaceBugSquadBot (a level-fit
 *    spot on the bot's continent), TargetMapOf / PlacedLevelOf / SlotOf (what the roster says about a bot).
 *  - ReportFinding() is the one place a finding is logged: the finished [BUGSQUAD] line of a failed check is built elsewhere
 *    (BugSquadFindingPolicy::FormatLine, src/Utils/BugSquadFindingPolicy.h) and logged as it is, at info level.
 *
 * Settings are AiPlayerbot.BugSquad.* (conf/playerbots.conf.dist). World thread unless said otherwise.
 */

#ifndef MOD_AWARE_BOTS_BUGSQUAD_H
#define MOD_AWARE_BOTS_BUGSQUAD_H

#include "Define.h"

#include <string>
#include <vector>

class Player;
class RandomPlayerbotFactory;
class WorldSession;

namespace BugSquad
{
    // AiPlayerbot.BugSquad.Enable. Read when the configuration loads.
    bool Enabled();

    // Reads the settings and forgets the accounts of an earlier load (a configuration reload runs the factory again).
    void LoadSettings();

    // The accounts the roster needs (0 while the squad is off), their names, and the ones the factory found or made.
    uint32 AccountCount();
    std::string AccountNameOf(uint32 accountNumber);
    void RegisterAccount(uint32 accountNumber, uint32 accountId);

    // Makes the characters of one squad account that do not exist yet, in roster order, and adds their guids to createdGuids.
    // Returns how many were made.
    uint32 CreateCharacters(RandomPlayerbotFactory& factory, WorldSession* session, uint32 accountId, uint32 accountNumber,
                            std::vector<uint32>& createdGuids);

    // Any thread. The account test is a short list read; the player test needs the session.
    bool IsBugSquadAccount(uint32 accountId);
    bool IsBugSquadBot(Player* player);

    // The list without the squad, for a pass of the module that works on the bots as a whole.
    std::vector<Player*> WithoutSquad(std::vector<Player*> bots);

    // What the roster says about a squad bot; -1 / 0 when the roster does not know it (not loaded yet, or the character does not
    // match its slot). SpecRoleOf is a SpecRolePolicy::Role (0 tank, 1 healer, 2 damage).
    int SpecRoleOf(Player* bot);
    uint32 PlacedLevelOf(Player* bot);
    uint32 TargetMapOf(Player* bot);
    // The slot's index in the roster, or -1.
    int SlotOf(Player* bot);

    // The gear quality (an item quality) and the purse per level (copper) of the placed bots.
    uint32 GearQuality();
    uint32 CopperPerLevel();

    // From RandomPlayerbotMgr::UpdateAIInternal, after the manager has restored its current bots and before it fills the
    // pools. Throttles itself (AiPlayerbot.BugSquad.IntervalSeconds).
    void Update();

    // The one place a finding is written to the log: the finished [BUGSQUAD] line of one failed check, logged as it is with the
    // playerbots logger at info level.
    void ReportFinding(std::string const& line);
}

#endif
