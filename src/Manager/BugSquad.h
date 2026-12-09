/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * The Bug Squad (design decision 0038): a small group of test bots that hunt server bugs. Off by default
 * (AiPlayerbot.BugSquad.Enable = 0): with it off nothing here runs and no account, character or guild is created.
 *
 * Phase 1 (this file): the roster and its life.
 *  - The roster comes from src/Utils/BugSquadRosterPolicy.h: per continent a team, every group of five a tank, a healer and
 *    three damage dealers, all classes, both factions on every continent, names "Bug..." that the client accepts.
 *  - The characters live on their own accounts (AiPlayerbot.BugSquad.AccountPrefix + a number, ten characters each), made
 *    by RandomPlayerbotFactory::CreateRandomBots like the other bot accounts. Like the higher batch (decision 0025) the
 *    accounts are also in the random bot account list, so the bots play with the random-bot strategies; this module takes
 *    them out of everything else a random bot is part of (the random pool, the level managers, groups, the finder, duels,
 *    the auction house, chat, guilds of other bots). IsBugSquadBot is the one test for that.
 *  - They are always on and count inside the bot budget: Update() puts every roster character into the manager's current
 *    bots before the pool is filled, so the random bots fill the rest of AiPlayerbot.MinRandomBots..MaxRandomBots.
 *  - Their level is placed (a test bot, decision 0035), once, by RandomPlayerbotMgr::RandomizeFirst, with gear of
 *    AiPlayerbot.BugSquad.GearQuality and a purse; the first placement puts the bot on its continent at a level-fit spot.
 *  - They join one guild (AiPlayerbot.BugSquad.GuildName), made by the first member that is online.
 *
 * Phase 2 hooks (not written yet):
 *  - Update() ends at a marked spot where the zone placement and the sweep of each team go: pick the zone for the team's
 *    level, move the team there, sweep it, move up. Placement helpers: RandomPlayerbotMgr::PlaceBugSquadBot (a level-fit
 *    spot on the bot's continent), TargetMapOf / PlacedLevelOf / SlotOf (what the roster says about a bot).
 *  - ReportFinding() is the one place a finding is logged: the [BUGSQUAD] line of a failed check is built elsewhere
 *    (src/Utils/BugSquadFindingPolicy.h) and handed to it.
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

    // The one place a finding is written to the log (the [BUGSQUAD] line, one per failed check).
    void ReportFinding(std::string const& line);
}

#endif
