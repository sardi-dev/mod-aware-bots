# Changelog

All notable changes to this project are documented in this file.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project follows [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Added
- **Bags first: bots buy and replace bags before gear** (2026-12-11)
  - Summary: with `AiPlayerbot.BagsFirst.Enable` (off by default in the module, on in the hub tmpl), a random bot on a sale or repair trip fills empty bag slots up to a level target (2 below 30, 3 at 30, 4 at 40) and replaces its smallest bag with a bigger vendor bag, selling the replaced one at that vendor. The budget stays the gear budget above the repair, training and travel reserves; purchases log `[BAG]` and count in [GEARSTAT].
  - Why: the old bag buying only filled an empty slot and never replaced a small bag, and the repair trip never bought bags, so bots stayed on the 16-slot backpack for levels (gear realism WP1/WP2, BT-971).
- **Gear realism measurement** (2026-12-11)
  - Summary: the [GEARSTAT] band line now also shows the average worn item level, average free bag slots and median carried gold, and the event counters count looted items by quality, loot skipped with near-full bags, hand-ins blocked by bag space, and equips done or failed. A rate-limited [EQUIP] line records slot and old/new item level.
  - Why: the gear realism audit showed under-geared level 30-39 bots without the numbers to see which part of the earning loop (bags, selling, drops, equipping) actually fails; measurement first, no behaviour change in this step.
- **Nearby questions, greetings and facts about the speaker** (2026-12-11)
  - Summary: a named, targeted or conversing bot rolls at 95 percent in local chat. Other questions and greetings have a configurable 60 percent floor. A skipped combat roll holds an addressed reply. Failed greeting rolls can produce a wave outside combat. The event log records silent decisions, and the chat request supplies current activity and up to four equipped items.
  - Why: players could get silence from a bot they addressed or receive an invented answer about its quest or gear.
- **Bug Squad, phase 1: roster, accounts, guilds and keeping to itself** (2026-12-09)
  - Summary: `AiPlayerbot.BugSquad.Enable` (default 0) makes 20 test bots on their own accounts (`.AccountPrefix`): per
    continent a team (`.Size.<Continent>`: 5, 5, 5, 3, 2) with a tank, a healer and damage dealers per group of five and all 11
    classes, at the start level of its continent (`.Levels.<Continent>`). A group is one faction (`.Faction.<Continent>`,
    default Pandaria Horde, Eastern Kingdoms Alliance, Kalimdor Horde, Northrend and Outland Alliance) with its own guild
    (`.GuildName.Horde`, `.GuildName.Alliance`); races are every race a class may be on its side, worgen, goblin and Horde and
    Alliance pandaren included, never the neutral pandaren. The roster is a pure policy (`BugSquadRosterPolicy.h`, 33 tests).
    The squad counts inside the bot budget, is never moved by the random teleport, resets, breaks or bot guilds, and has no
    invites to or from outsiders, finder groups, battleground or arena queues, duels, auction house, gear errands or public
    chat (whispers are answered), all through `BugSquad::IsBugSquadBot`. `BugSquad::Update` and `BugSquad::ReportFinding` mark
    where the zone placement, the sweeps and the finding log go. Switched off, the bot code reads the key once at the start
    and does one relaxed atomic load at each integration point (no lock, no database read, no per-bot lookup). The key and the
    roster keys are read once at the start, so a change takes a restart; a start already deletes every saved selection, so the
    squad is never logged in as ordinary bots. The squad's slots are reserved inside the standard pool's target (the random bots
    fill the rest, the surplus is dropped once, squad logins wait below the target for it, one per tick), squad accounts carry a
    mark in their e-mail and an account without it is never used, squad
    characters keep their saved seats when the roster changes, a guild of the same name is only adopted when a squad character of
    that faction leads it, and the squad never speaks in public channels, the guild chat or say and yell.
  - Why: bots that play the server like players are the cheapest way to find server bugs; they must not disturb the human
    players or the random population, must not skew the random bot numbers, and the realm keeps the core's two-side group and
    guild options off, so a group is one faction.
- **[SLOWAI] line for slow bot AI updates (BT-949)** (2026-12-07)
  - Summary: `AiPlayerbot.SlowAiLogMs` (default 0 = off): the engine times each trigger check and action of a tick and
    `PlayerbotAI::UpdateAIInternal` logs an update of at least that many ms with the bot, map, zone, state and its slowest
    trigger and action.
  - Why: the core's [SLOWTICK] line showed the remaining hitches at 800 bots are single bot AI updates of 100 to 180 ms
    on one map; the performance monitor cannot be left on and does not say which bot.
- **Slow core activity for bots no player can see (BT-946, scaling plan stage 2.1)** (2026-12-07)
  - Summary: `AiPlayerbot.SlowInactiveBots.Enable` (default 0), `.IntervalMs` (500), `.Maps` (empty = all). Each full
    activity decision (`PlayerbotAI::AllowActivity`) now sets the bot's core session activity: Full while the bot is
    active (a rule of `AllowActive` or the rotation) or has a pet, summon, charm or vehicle; Slow when it is allowed to do
    nothing, so the core skips the creature cells around it and runs `Player::Update` once per interval with the
    gathered time (core fix in the same build). A Slow bot that starts a fight, gets a master or group, or arrives in an
    instance is decided again at once; the human's wake scan makes nearby bots active as before. About once a minute
    `[ACTIVITY]` counts full, slow and fighting bots. Rules in `src/Utils/SlowInactivePolicy.h`, test
    `tests/test_slow_inactive_policy.cpp`.
  - Why: the scaling plan found that bot decisions are about 8 percent of the map thread time and the world around idle
    bots most of the rest; the core lever existed and was never set. Owner, 2026-12-07: pilot on Outland first. The build
    review moved rotation-active bots to Full (their quest and grind areas must keep updating) and kept pets in range.
- **Skill tier mistakes, step 1: missed interrupts (ADR 0037 phase 2, BT-945)** (2026-12-07)
  - Summary: `AiPlayerbot.SkillTiers.Mistakes.Enable` (default 0). `src/Utils/SkillMistakePolicy.h` rolls a stable miss
    per bot and cast (expert 0, good 3, casual 12 percent); `src/Utils/InterruptOccurrenceCache.h`, kept per bot on
    `PlayerbotAI`, gives one occurrence number per enemy cast (caster, spell and the cast itself), so the interrupt
    trigger and action agree and the next cast is rolled again. `BotSkill::MissesInterrupt` applies it to the generic
    PvE group interrupt only (`InterruptSpellTrigger`, `CastSpellOnEnemyCasterAction`); solo, battleground, arena and
    player casters keep their paths. Debug line `[TIER] ... lets ... go by`. Tests in
    `tests/test_skill_mistake_policy.cpp`.
  - Why: the owner's tier decision (ADR 0037): tiers differ by human-like mistakes, not slowness; good stays
    dependable. The earlier draft stopped because the trigger and the action saw a cast at different times.
- **Hand-in trips fly between known flight paths (BT-942)** (2026-12-07)
  - Summary: `AiPlayerbot.QuestHandInFlight.Enable` (default 0, with `MinDistance` 800 yd and `MaxWalkToMaster`
    300 yd): when a same-map hand-in trip starts, a trip of 800 yd or more, or one whose walk path is not complete,
    looks for the nearest known flight master and an affordable route over known nodes that ends nearer the ender;
    the bot walks to the master, pays the fare through the existing flight action, lands and resumes the walk with
    the same trip and budget. A failed approach or refused taxi falls back once and is remembered per bot and quest;
    a trip with no walk path and no flight gives up at once (an incomplete path counts only within 300 yd, since the
    path finder also returns one past its length limit). Lines: `[QUEST] ... hand-in by flight started`,
    `landed, resumes the hand-in`, `flight fell back: <reason>`, `gives up early`. Rules in
    `src/Utils/QuestHandInFlightPolicy.h`, tests in `tests/test_quest_hand_in_flight.cpp`.
  - Why: on 2026-12-06, 393 of 676 hand-in trips were given up in 6.4 h, most of them walks of 200 to 2000 yd with
    no or an incomplete path, while the planner never chose a flight as long as any walk existed.

- **Hidden tier hints in natural chat: join, duel and promotion lines (ADR 0037 point 3)** (2026-12-06)
  - Summary: New `AiPlayerbot.SkillTiers.Lines.Enable` (default 0), `src/Mgr/Text/BotTierLines.h/.cpp`, rules in `src/Utils/TierLinesPolicy.h` and the pools in `src/Utils/TierLinesText.h` (156 lines, 12 per pool: join by tier, duel accepted for casual and good, duel won and lost by tier, promotion to good and to expert), the same lines as text table rows `tier_<moment>_<tier>` in `sql/playerbots/updates/db_playerbots/2026_12_06_00.sql` (a test keeps the two equal). Greeting: `AcceptInvitationAction` and the finder manners' hello take the line of the bot's tier instead of the plain greeting (60 percent before the personality's chattiness, through `BotVoice::Say`, so its cooldowns and recent-line memory apply; the manners' hello keeps its own roll); a bot that was promoted (the pending note `skill_promo`) says its promotion line in place of the greeting at the next group with a player in it, without a roll but not past the voice's gaps (new `BotVoice::Priority::STATED`); the note is chosen only while a player is in the group and cleared only after the line went out, and the finder manners mark the hello done only after it was said and keep trying while the group lasts. Duels: a bot with a tier owns its duel chat against a human: accept 35 percent for casual and good bots, never for an expert; result 40 percent; one hint per bot and opponent every 60 seconds; `/say` through the new `BotVoice::SayOpen` (no group needed, the per-bot gap and the bot's last lines apply). `AcceptDuelAction` and the duel end hook ask `BotTierLines` first and `AiChat::OnDuelEnd` gets a `lineOwned` flag (the memory event still counts, no second line is sent). No hints in battlegrounds or arenas.
  - Why: ADR 0037: the owner cannot tell a casual bot by design from a bug, and a tier that shows in how a bot talks does it without a command or a label (no command layer).

- **The owner's groups get tanks and healers from good and expert bots only (ADR 0037 point 4)** (2026-12-06)
  - Summary: New `AiPlayerbot.SkillTiers.OwnerGroupRoles.Enable` (default 1), rules in `src/Utils/OwnerGroupRolePolicy.h` (tests in `tests/test_skill_tier_policy.cpp`), asked through `BotSkill`. A casual bot is skipped for a tank or healer slot where the module picks bots for a player: in `LfgFill.cpp` the native tank and healer fill, the healer switch of a free hybrid, the tank switch of a free damage bot, the native tank or healer that leaves a bot-only party for a slot, the re-queue of a queued damage bot as the healer, and the queue itself (a casual tank or healer already queued, as the five bots of a bot-only run are, is left out of the pool that counts a player's roles and leaves the queue when a player waits for one of its dungeons: the player comes first). Direct invites: a casual tank or healer bot asked into a group by a player standing in a dungeon or raid (an invite or a join request, `AcceptInvitationAction.cpp`) declines in character with a line of the new pool `tier_decline_role` (8 lines, no tier word); invites in the open world stay as they are. In `BotLfm.cpp` a party of bots only recruits as before; once a player is in the party or has been invited, the bots that answer its post follow the rule, a casual tank or healer member that is not the leader steps out with a line from the same pool (a bot cannot change its role, and the recruiting fills the slot again), and a party led by a casual tank or healer takes no player (its leader cannot step aside). Damage slots keep the natural mix. The `[LFGFILL] ... no free bot fits` line counts the casual bots held back, only those that passed every other check. Nothing else changes: the core's own queue matching and the composition of bot-only finder runs are untouched.
  - Why: ADR 0037: a casual tank or healer plays slowly enough to read as lag, and a group needs one dependable bot in each of those roles. The risk is a band with no good or expert tank or healer free: the player then waits instead of getting a casual one (the switch is off with 0). A casual bot queued by the core's own matching in the instant before a pass releases it can still be matched; the pass runs every few seconds.
- **Weekly promotion of the skill tiers by real experience (ADR 0037 point 5, part 2)** (2026-12-06)
  - Summary: New `AiPlayerbot.SkillTiers.Promotion.*` (`Enable` default 0, `IntervalHours` 168; the other 14 keys hold the thresholds, documented in `conf/playerbots.conf.dist`), the pass in `src/AI/BotSkillPromotion.cpp` and the rules in `src/Utils/SkillTierPolicy.h` (tests in `tests/test_skill_tier_policy.cpp`). Every 5 seconds on the world thread it asks for the saved criteria progress of up to 3 online random bots whose weekly check is due (`characters.character_achievement_progress`, an asynchronous read, at most 6 in flight; a scan for due bots every 10 minutes). Levels never count. The numbers are duels won and lost (`WIN_DUEL` 76, `LOSE_DUEL` 77), battleground wins (`WIN_BG` 1, one count per map), arena wins (`WIN_ARENA` 32 per map, `WIN_RATED_ARENA` 37: the core counts rated matches only), boss kills (`KILL_CREATURE` 0 where the creature is a world boss, binds the instance or carries the boss flag) and the dungeon runs the module counts when a run finishes (`skill_clears`, `LfgMannersAction`). Criteria that count the same thing take the largest counter, so nothing counts twice. The first check only saves a snapshot; later checks score the experience since the snapshot (points per kind, each kind capped at 50 percent of the score needed, duels only with at least 20 decided duels and a win rate of 55 percent for good, 65 for expert) and raise a bot one step when the score reaches 300 (casual to good) or 900 (good to expert). 25 percent of the casual bots (fixed per guid) never grow; promotions to expert stop when the experts, with this promotion, would stand over their share plus 5 points of the online random bots (the count after the promotion is tested, so a small population cannot overshoot by one). A dungeon run counts once per instance, so a second run of the same group counts again. A read that is late stays in flight (and counted against the limit of 6) until it answers or, after 30 minutes, is given up. One `[TIER]` line per promotion and a weekly summary line. The saved values are `skill_tier`, `skill_check` (data: the snapshot), `skill_clears` and `skill_promo` (read by the join line, next change); none holds a name or a human's guid. `RandomPlayerbotMgr::SetValueFor` gains a data overload and a guid overload.
  - Why: ADR 0037: a bot should visibly improve with experience, and a weak bot should be weak by design, so the check asks the core's own statistics instead of the level. The read is one asynchronous query per bot per week, so the AI tick pays nothing.

- **A bot's skill tier is read once per login, kept on the bot, and a stored promotion lifts it (ADR 0037 point 5, part 1)** (2026-12-06)
  - Summary: `BotSkill::TierOf` no longer asks `RandomPlayerbotMgr::IsRandomBot` (a scan of the list of online random bots plus a character cache lookup) on each of its 128 call sites. The first ask of a session reads the bot's saved value `skill_tier` (`RandomPlayerbotMgr::GetValue`) and keeps the tier on the bot's `PlayerbotAI` (`SkillTierCache`, an atomic code); later asks are one hash lookup and one atomic read. The tier a bot plays at is the better of the tier its guid gives it and the stored one, so a stored promotion lifts a bot and nothing ever lowers it, and changing the shares later only moves bots with nothing stored. `BotSkill::Promote` saves a promotion for ten years (`SetValueFor`; `SetValue` would forget it after `MaxRandomBotInWorldTime`) and applies it at once. The ladder arena team tier keeps its precedence. Rules and tests in `src/Utils/SkillTierPolicy.h` and `tests/test_skill_tier_policy.cpp`. Nothing promotes yet: the weekly check comes with the next change.
  - Why: A tier that changes (ADR 0037) must be stored per bot, and `TierOf` runs on every AI tick of every bot, so the store may cost nothing per call.

- **Random bots lean toward busy grids when they pick a grind spot, a camp or a flight zone; online humans' levels stay as before (BT-824, ADR 0036)** (2026-12-06)
  - Summary: new `src/Manager/SpreadCensus.h/.cpp` and the rules in `src/Utils/SpreadWeightPolicy.h` (tests in `tests/test_spread_weight_policy.cpp`). `SelectRandomGrindPos` and `SelectRandomCampPos` (`NewRpgBaseAction.cpp`) draw their spot, and `TravelMgr::GetOptimalFlightDestinations` its zone, with a weight of `1 + TravelBonus * min(players, 3) / 3` for the grid (zone) the destination is in, from a census of where the players stand that the world thread rebuilds at most every 5 seconds (only while a switch needs it). Capital draws, zones and levels in the owner band, and levels within `ProtectHumanLevels` of an online human are drawn as before. `RandomTeleportToLocs` also honours `ProtectHumanLevels`. Switches `AiPlayerbot.SpreadWeighting.Travel.Enable` (default 0), `.Travel.BonusPercent` (50) and `.ProtectHumanLevels` (0); with the defaults nothing changes.
  - Why: 196 of 242 occupied grids held two bots or fewer (heaptrack, 2026-12-01) and every grid costs about 10 MiB; the world also updates the cells around each bot, which is most of the map update time behind the ticks of 100 ms or more. The placement lean (BT-828) only acts when a bot is placed, while bots re-pick their destination all day.
- **"[GEARSTAT]" summary of how the random bots are dressed and what the gear sources did (gear audit 2026-12-06)** (2026-12-06)
  - Summary: New `AiPlayerbot.GearStat.Enable` (default 1) and `.Minutes` (30); `src/Manager/GearStat.cpp`, formatting and arithmetic in `src/Utils/GearStatPolicy.h` (tests in `tests/test_gear_stat_policy.cpp`). Every 30 minutes the world thread (after the map threads, so no bot changes meanwhile) logs per level band of 10 the online random bots, the average worn pieces of the 16 audit slots, the average bot level minus the required level of the worn pieces, the average empty or very poor slots and the average completed quests not handed in, then the gear counters of the interval and since the start (`GearStatCounters.h`, relaxed atomics, bumped on the map threads). The vendor counters cover both `BotShopping::CountUpgradesAt` (the check, called from `BuyUpgradesAt`) and `BuyAction` (the gear-only buy, which scans every vendor in range): see the key list in `conf/playerbots.conf.dist`. The summary also prints at shutdown.
  - Why: Gear audit 2026-12-06 needs a before and after: nothing counted how many slots the bots fill or why a vendor visit bought nothing.

- **Gear errand: a bot with empty or very poor slots shops at a vendor of its town (gear audit 2026-12-06)** (2026-12-06)
  - Summary: New `AiPlayerbot.GearErrand.Enable` (default 0); rules and tests in `src/Utils/GearGapPolicy.h` and `ErrandPolicy.h` (`Errand::Gear`, after the repair, vendor, trainer and profession needs and before mail), wiring in `src/strategy/actions/GearErrand.cpp` and `NewRpgAction.cpp`. A random bot of level 10 or more with 3 or more empty or very poor core slots (required level 15 or more below the bot; head, neck, shoulders, chest, waist, legs, feet, wrists, hands, back, both rings, main hand) draws the town errands a little more often (`DrawWeight`), and in reach of vendors (200 yd) reads up to 4 of them, nearest first, at most every 10 minutes (`BotShopping::CountUpgradesAt`) and walks to the first that sells an upgrade it can pay for with its gear budget; at the counter `BotShopping::BuyUpgradesAt` buys and wears it, and the errand does not repeat for an hour. `CountUpgradesAt` counts "bad equip" into an empty slot as an upgrade too (also on the sale and repair trips). `BotShopping` and `BuyAction` count why each gear item was or was not bought (`GearStatCounters.h`).
  - Why: Gear audit 2026-12-06: bots bought vendor gear about 10 times a day among 400 (3 times on one day), only on a sale or repair trip next to a vendor that happened to sell an upgrade, and never for an empty slot.

- **Auction house for gear: bind-on-equip pieces a bot cannot use wait for the house, and a piece for an empty slot counts as an upgrade when buying (gear audit 2026-12-06)** (2026-12-06)
  - Summary: New `AiPlayerbot.Auction.GearHold.Enable` (default 0), rules and tests in `src/Utils/GearAuctionPolicy.h` and `tests/test_gear_auction_policy.cpp`. With it on, `BotSale::SelectItemsToSell` leaves an armor piece or weapon of uncommon quality or better in the bags of an auction participant when the core allows an auction for it (`CanAuctionItem`: no soulbound or bind-on-pickup piece), a class can use it, the price table has a range whose minimum is at least the vendor price plus 10 percent and beats the vendor after the 5 percent deposit and cut; at most 6 pieces per bot, none with the bags 70 percent full, none for more than 48 hours (`HoldBook`, wall clock, a restart gives a piece another 48 hours). The auction buyer's gear need (`NeedFor`) uses `GearGap::IsUpgrade`, so "bad equip" into an empty slot counts like "equip" and "replace". Counters `auctionGearHeldBack`, `auctionGearListed`, `auctionGearBought`.
  - Why: Gear audit 2026-12-06: the house held 9 listings and no gear; every green or blue piece went to the vendor first (gear is "unwanted loot" in the vendor rule), the buyer found nothing to buy (3 gear plans with a purchase in 311 plans) and ignored pieces for empty slots.

- **Quest backlog: gear rewards first, a cap on the flight-path wait, far quests dropped after three days (gear audit 2026-12-06)** (2026-12-06)
  - Summary: New `AiPlayerbot.QuestBacklog.Enable` (default 0), `.FlightWaitHours` (24) and `.AbandonDays` (3); rules in `src/Utils/QuestBacklogPolicy.h` and `QuestHandInPolicy::PickDistance`, tests in `tests/test_quest_backlog_policy.cpp`. With it on: a hand-in whose quest pays an armor piece or weapon the bot can use as an upgrade (`GearGap::IsUsableUpgrade`, which also counts "bad equip" into an empty slot) counts as half the distance in the trip pick; the wait for a flight path (`QuestFarTripsNeedFlightPath`) ends 24 hours after the bot's log first showed the quest complete; a completed quest whose ender is `QuestFarHandInYards` or more away, or on another continent, is dropped after 3 days (`[QUEST] ... drops completed quest ...`, held 24 hours, class and profession quests kept). "Completed since" is kept per bot and quest in the bot's persisted event values (`quest_done_<id>`, `src/Manager/QuestBacklog.cpp`), so a restart does not reset it; the stamp goes when the quest is taken again, rewarded (`PlayerScript::OnQuestAdd`, `OnQuestReward`) or dropped. Nothing is granted: a bot still turns the quest in at its ender. Counters in `GearStatCounters.h`.
  - Why: Gear audit 2026-12-06: random bots of level 30 to 49 carried about 11 completed quests each (839 different quests in the 400-bot log, most of them breadcrumbs), a hand-in trip ended in a turn-in a third of the time, and 8,846 "waits for a flight path" lines had piled up.

- **Party chat answers every line in a dungeon or raid** (2026-12-04)
  - Summary: new `AwareAi.Chat.PartyChance.Instance` (default 100) replaces `AwareAi.Chat.PartyChance` (30) while the
    human is in a dungeon or raid; open-world party lines keep the base chance.
  - Why: the owner asked his Gnomeregan group how to open a locked door and nobody answered: 70 percent of party lines
    got no reply by design.

- **Arriving on a map is one step for the teleport ack and the per-tick check; the Terrace difficulty is part of the marker (BT-906 review)** (2026-12-04)
  - Summary: `PlayerbotAI::OnArrivedOnMap` does the instance strategies, the healer dps choice for the map and, after a map change, `Reset(true)`; `HandleTeleportAck` and the per-tick check both call it, so a healer that enters a dungeon by the finder gets the same choice as one that arrives by a teleport ack. The applied marker also holds the map's difficulty (`instanceStrategyDifficulty`): Terrace of Endless Spring, normal then heroic, chooses its strategy again (without a reset of the bot's fight). The Terrace check in `ApplyInstanceStrategies` uses `FindMap()`, not `GetMap()` (it asserts for a bot between maps). Rules and tests in `InstanceStrategyPolicy.h`.
  - Why: Review of build 81: the first version of the per-tick path applied the strategy only, a difficulty change on the same map was never seen, and `bot->GetMap() &&` was no guard for a bot in a far teleport on map 996.
- **Instance strategies are applied when a bot's map changes, not only where a teleport ack finishes (BT-906)** (2026-12-04)
  - Summary: `PlayerbotAI` keeps the map its instance strategies were chosen for (`instanceStrategyMapId`, set in `ApplyInstanceStrategies`); each AI tick compares it with the bot's map and applies them again on a mismatch (`InstanceStrategyPolicy::Due`, tests in `tests/test_instance_strategy_policy.cpp`), honouring `AiPlayerbot.ApplyInstanceStrategies`. `ApplyInstanceStrategies` logs one `[INSTANCE] <bot> on map N: strategy X applied` line (or `not registered`). The Wise Mari scan for adds is 100 yd (was 60: the group waits at its leader 62 to 65 yd from the first two fountains).
  - Why: Build 80 Temple of the Jade Serpent run (2026-12-04 06:52 to 07:02): not one `[TJS]` line, the group idle at its leader for 480 s while the second Corrupt Living Water (core fix working: it stayed in combat, no evade) lost 1.6k hit points a second, and no "Added mop-tjs instance strategy" whisper reached the leader. The core's dungeon finder finishes a bot's teleport itself (`LFGMgr::Teleport` calls `WorldSession::FinalizeBotTeleport` right after `TeleportTo`, since 2026-09-22), so `PlayerbotHolder::UpdateSessions` never saw the bot "being teleported" and `HandleTeleportAck`, the only place that applied the dungeon strategy on a far teleport, never ran. Every dungeon strategy was therefore missing for bots that entered by the finder.
- **A completed quest whose hand-in point shows no ender on three visits is abandoned (BT-931)** (2026-12-04)
  - Summary: New pure rule `src/Utils/QuestEnderGonePolicy.h` (tests in `tests/test_quest_ender_gone.cpp`). When a bot stood at the hand-in point of its completed quest (within 15 yd, the POI walk done: the five minute stay ran out, or it stood still there) and no creature or game object that ends the quest is within 60 yd and in its sight (alive or dead; `NewRpgBaseAction::QuestEnderInSight`), it counts an empty visit in the quest's retry entry (`QuestRetryPolicy::Failure::noEnderVisits`); on the third it abandons the quest (`DropQuest(questId, true)`) with `[QUEST] <bot> abandons completed quest <id> <title>: no ender in sight at its hand-in point on 3 visits`, each visit logged before. A far ender never counts, a quest with no ender in the data never counts, class and profession quests are kept, and a hand-in or any progress clears the count with the entry. Switch `AiPlayerbot.QuestAbandonGoneEnderEnable` (default 1).
  - Why: Owner decision 2026-12-04 (BT-927): complete quests were never dropped, so three Gilneas bots stood on the hand-in point of 14098 "Evacuate the Merchant Square" 171 times in build 80 and 162 stand-still recoveries; the ender is phased away for characters that skipped its hand-in.
- **A hand-in trip that gives up at a spot holds that spot at once and longer on repeats; an errand NPC the bot cannot reach is held; no quest POI under the world (BT-924 to BT-926)** (2026-12-04)
  - Summary: (BT-924) With the new switch `AiPlayerbot.QuestSpotEscalateEnable` (default 1) the BT-831 trip spot book counts one hand-in trip that gave up because the bot could not get on (the stuck reasons always; "no route to the ender's continent" and "out of time" when the trip ended where it began) at the spot where it ended, whether the trip walked there or began there, and holds hand-in trips from that spot (40 yd) at once for 10 minutes of play; a spot held again within an hour of play of the end of its last hold is held twice as long, up to 80 minutes (`TripSpotBook::NoteStationary(..., escalate)`, `NextHoldMs`, `QuestRetryPolicy::IsSpotReason`). The `[QUEST] ... starts no hand-in trip from here for N minutes: a trip gave up here (<reason>)` line names the hold. Off, the BT-831 rule is unchanged. (BT-925) A town errand (auctioneer, mailbox, vendor, trainer and the others) whose NPC or object the bot did not reach in the errand's time while standing still goes to the walk loop guard as the new kind `errand-unreached`: the target is held near that spot for 30 minutes to 2 hours, the errand search (`FindErrandTargets`) skips held targets, so a due auction visit waits, and the bot pauses or takes the guard's recoveries; an auction errand is passed as an auction trip and never takes the stuck teleport. Under `AiPlayerbot.WalkLoopGuardEnable`. (BT-926) The height of a quest POI (no z in `quest_poi_points`) takes the water level only next to a valid terrain height (`src/Utils/QuestPoiHeight.h`); where the terrain read finds nothing the POI is skipped instead of getting the grid's default water level of -500.
  - Why: Build 80, 15 hours at 500 bots: 130 chains of two or more hand-in give-ups by one bot at one spot, 122 of them with different quests (Thelaea 20 give-ups in 12 hours from one Azuremyst spot, Bramilion and Tasendra four and five stand-stills at one Un'Goro and one Desolace spot); in 77 chains the first trip had walked to the spot and stuck there, so the BT-831 count of trips that did not move never saw it, and 127 of the second give-ups left from that spot without moving. Replayed on that log the new rule leaves about 37 such chains instead of 130 and the longest at 3 instead of 20. Koyith stood in a one-polygon pocket 21 yd from the Undercity auctioneer and gave up the auction errand 18 times in 15 hours, its visit due again a few minutes after each give-up. Two bots stood at (-1790,1427,-500) in Gilneas City under the world on the hand-in POI of quest 14204.
- **Wise Mari: a droplet or a bot that cannot move is no reason to shelve the add, and a hop needs ground along the way (BT-899 review 2)** (2026-12-03)
  - Summary: `StraightApproach` now returns what the hop came to (`MopTjsPolicy::HopResult`): hopped, not applicable (a droplet, a vehicle, a bot that cannot move for a moment), exhausted (no stage left) or refused (ground, liquid, sight or hazard said no). After a stalled walk only the last two mark the add unreachable for 20 s; for the first two the walk by path goes on. The ground is also tested under four points along the hop, not only at the landing, so a hop does not float across the pool.
  - Why: Review of the first fix: a droplet that the bot gained less than 1.5 yd on in 3 s was shelved with all its hops left, and a bot rooted for a moment shelved the water it was after and backed its walk off.
- **Wise Mari straight hops: ground, water and sight are checked, hops are short, the count is kept per add (BT-899 review)** (2026-12-03)
  - Summary: (1) A hop lands only where the ground found there fits the line from the bot's height to the add's (1.5 yd near the add, 3 yd elsewhere, `MopTjsPolicy::GroundFitsHop`); with no such ground, or a landing in liquid where the add's own spot is dry, no hop is made (the fall back to the add's height is gone). (2) The line from the bot to the landing must be in sight at chest height (`isInLineOfSight`), a hop is at most 25 yd (`HOP_MAX_YARDS`, longer ways take several hops), the way is sampled against the live hazards at four points, and only a Corrupt Living Water (it stands where it spawned) is hopped to, never a droplet. (3) When no hop is left or none is safe after a stall, the add is marked unreachable (it goes behind the others for 20 s) and the bot no longer returns to the endless walk to the end of a partial path; the hop count of an add is kept for 60 s when the pick moves to another add and back (`MopTjsState::RememberHops`). (4) The group's main tank is tested with `IsInWorld` and `FindMap`, not `GetMap` (a far teleport on another map thread asserts); the same in `GDTriggers.cpp`. (5) No hop for a bot that cannot move (rooted, stunned, casting: `IsMovingAllowed`). (6) The opener wait is kept and described as it is: only on an add with no victim, a bot that is not the tank waits up to 12 s while the main tank is alive and not yet in melee range; with the core fix that keeps the water in combat at its fountain the water keeps its victim, so the wait seldom applies and is only a guard for an add that goes idle.
  - Why: Adversarial review of BT-899 before the build: the hop could hover over the pool or a drop, walk into water, through a pillar or rim, 60 yd at a running droplet, and after four hops the bot went back to the partial walk with the count restarting on every pick change.
- **Wise Mari: a bot that cannot get nearer to an add by path walks straight at it, and the others wait for the tank to open on an idle add (BT-899)** (2026-12-03)
  - Summary: `MopTjsAttackLivingWaterAction` now follows the add until the bot can fight it from where it stands (`MopTjs::InAttackRangeOf`: a melee bot in melee range, a ranged bot in sight within 35 yd; the trigger is active until then, not only without sight). `MopTjsState::ApproachStalled` records how near the bot got; when the walk by path (`ReachCombatTo`, which accepts a partial path) brings it no nearer than 1.5 yd for 3 seconds, or the path is refused, the bot launches a straight hop (`StraightApproach`, `MovePoint` without path): a melee bot to 2.5 yd from the add, a ranged bot in stages to 20 yd, then 10, 4 and 2.5 yd while it still has no sight, skipping a stage that would bring it less than 4 yd nearer (`MopTjsPolicy::HopStage`, `HopStopYards`), at most four hops per add, the end point checked against the live hazards (`DungeonHazards`). A bot that is not the tank waits up to 12 seconds before it hits an idle add (one without a victim, as after an evade) while the group's main tank is alive and not yet in melee range of it (`MopTjsPolicy::OpenerMayAttack`). `[TJS] <bot> walks straight to <add> ...` names each first hop. Pure rules in `src/strategy/dungeons/MopTjsPolicy.h` and `src/Utils/MopTjsState.h`, with tests.
  - Why: Temple of the Jade Serpent proof runs on build 79 (2026-12-03 11:06 and the debug run 12:05): Wise Mari never died, both runs ended at the script's 419 s limit with the fourth Corrupt Living Water at full health. It spawns on the east fountain (1075.2, -2561.3), a platform that the navmesh tiles show as a patch apart from the walkway, and attacks the healer; a creature that cannot path to its victim evades after five seconds (the fork's `CREATURE_NOPATH_EVADE_TIME`; the client saw combat start and stop 4.7 s apart, hit points full, no hit afterwards). From then on it stood idle 22 yd from the group: the tank had it as target with no sight ("[TANK] ... stalled=15s dist=20.1 los=0"), the hunter and the mage failed every cast with "line of sight" (result 50), and the walk by path ended on a partial path next to the platform, so nobody went near it for 190 seconds. The three waters before it died because the group stood at their fountains.
- **Walk loop guard: a goal the bot cannot reach ends the task, a short pause, other work (BT-892 to BT-895)** (2026-12-03)
  - Summary: (BT-892) New pure rule `src/Utils/LoopGuardPolicy.h` (tests in `tests/test_loop_guard_policy.cpp`) over goal slots added to the bot's own trip spot book (`TripSpotBook::Goal`, eight per bot, wall clock). A failed walk is noted with the bot's spot and the goal: a stalled route walk (walk, dock, taxi and portal walk stalls, when the trip abandons) and 3 minutes of standing still toward a destination trip the guard at once, a route point refused 3 times within 30 minutes from within 10 yd trips it on the third. On a trip the task ends (an active hand-in trip fails as "stuck on the way", an auction trip ends), the bot pauses where it is for 30 s to 2 min of wall time (RPG_REST with its own duration, half of them sitting) and the next status draw picks other work; one `[LOOPGUARD] bot=... kind=... map=... spot=(...) goal=(...) task=... fails=... seconds=... hold=...m held_before=... idle=...s sits|stands` line. The goal is held for 30 minutes, doubled up to 2 hours when it trips again within 2 hours of its last hold: a stalled route point or dock from anywhere (every route through it leads back to the same spot), a destination the bot stood still toward only within 40 yd of that spot. (BT-893) `MoveFarTo` refuses a walk to a held goal (the task ends, debug line). (BT-894) A roam trip whose route passes a held point is not started (`noroute loop-guard`). (BT-895) The stand-still recovery (`[STUCK]`) pauses the bot in place through the guard instead of a patrol around the spot; after a guard pause inside a trip `MoveFarTo` makes no fallback walk that tick. Switch `AiPlayerbot.WalkLoopGuardEnable` (default 1).
  - Why: Owner, 2026-12-02: "the bots should feel more human, they can be idle or moving here and there but not those crazy loops of minutes"; decision 2026-12-03 on what the guard does. Build 78, 17.2 hours at 500 bots: 733 walk stalls, 34 dock walk stalls, 145 refused route points and 1143 stand-still recoveries, about 5000 bot-minutes, with the same bots back at the same spots for hours (Vosnin seven stalls in four hours on one Orgrimmar terrace at the same route point, with seven different quests; Toravun seven stand-stills at one spot toward one destination; Koyith one Undercity point refused twelve times).
- **Dock approach: below a boat dock or zeppelin tower the bot walks the ramp, and gives up after 30 s (BT-891)** (2026-12-03)
  - Summary: In the walk to a boat or zeppelin leg (moving transports only), a bot within 20 yd of the dock node in 2D and more than 12 yd above or below it walks the dock's own walk path from the travel graph (the link path that ends at the dock, turned toward it; of several, the one with a point nearest the bot on its own level), one point at a time: the point after the nearest one on its level within 40 yd (`TransportWalkPolicy::NextApproachPoint`, `PickApproachPath`). When it gets no point further for 30 s of wall time, or has no ramp point on its level and stays below for 30 s, the trip ends with `dock-walk-stall` (the walk-target line gains `approach=<next>/<points>`) and the loop guard books the dock. A bot that was elsewhere for 10 s starts a new approach. Switch `AiPlayerbot.DockApproachEnable` (default 1).
  - Why: Ledger BT-891: the owner watched Gritake pace about 3 minutes at the foot of the Orgrimmar zeppelin tower; the dock walk aimed straight at the platform point (1833.5,-4391.5,135.3) from z 103.7 below it, where no navmesh path goes, and stalled until the 120 s walk stall of active time ran out (one trip took 2979 s). The Orgrimmar towers, the Exodar pier and the Grom'gol tower were the top dock stall spots of build 78.
- **The Jade Serpent strategy keeps its holds per bot, and a refused walk to an add backs off (BT-889, BT-890)** (2026-12-02)
  - Summary: The 20 second hold on an add whose walk was refused, the 10 second gap between the `[TJS] living water` lines and the 3 second lift of the avoid silence now live in `PlayerbotAI::tjs` (`src/Utils/MopTjsState.h`: eight slots, plain clock readings, no allocation) instead of thread_local maps. After a refused walk to an add the action starts no new path search for one second.
  - Why: A bot's tick runs on either map worker, so the old maps held a mark only on the thread that wrote it and were never pruned; and when the only add was refused, a path search ran on every AI tick.
- **The healer's step into sight: guid lookups, hazard-safe fallbacks, tank by group, spot heights, no search out of a fight (BT-883)** (2026-12-02)
  - Summary: The picked member is kept by guid and found again on the healer's own map in `isUseful` and `Execute` (the value is cached for a second, in which a member can log out or change map); the tank is found by scanning the group (the "main tank" value drops a tank out of the healer's sight, so every spot used to count as seeing him); BT-175's straight walk and the BT-155 walk to the tank wait while a dungeon hazard is live and the step owns the walks; spot sight tests no longer lift the spot by the eye height twice and the ground search starts `SPOT_MAX_DZ` above the member, so a ledge over him is found; out of a fight only a fighting member out of the healer's sight counts (`CountsAsUnseen`), so the step does not pull the healer off the follow walk after a pull; the fallback walk's log line names the real reason.
  - Why: Pre-build review of build 79: a raw pointer cached for a second could be tested across maps on another map's thread, and the hazard and tank cases contradicted the entry above.
- **The healer steps into sight of a hurt member she cannot heal (BT-883, BT-884, BT-885, BT-886)** (2026-12-02)
  - Summary: (BT-883) New value `healer sight member` and action `healer step into sight`: a group member under the tier's health line (core 60 percent, tank 75; good 75 and 90; expert 90 and any tank loss) who has stayed out of the healer's sight or heal range for 3 seconds is the target; the tank first, then the least health. The healer searches 36 spots on three rings round him within her heal reach (never past 40 yards), keeps those that see him (and prefers those that also see the tank), asks the navmesh for a complete path to the best four (at most 3 times the straight line plus 20 yards and 90 yards), and walks to the first that `MoveTo` takes; with no spot she walks to him by `ReachCombatTo` (path, BT-858 fallback). She searches at most every 4 seconds, leaves a launched walk alone for 8, does not walk while she drinks or has no mana, and gives up for 20 seconds after a refused walk or five searches for one member without sight. Pure choices in `src/Utils/HealerSightPolicy.h` with `tests/test_healer_sight_policy.cpp`. (BT-884) The straight walk BT-175 gave a hurt member (`HealerTankToReachValue`) now runs only during the 20 seconds after the step gave up. (BT-885) `DungeonHazards` gives walks that choose a standing place the live ground hazards of the map: the spots and the way to them keep out of the Temple of the Jade Serpent shapes (Sha residue, Wise Mari's waters, Liu's waves, Touch of Nothingness); other maps answer none until their strategy adds a collector. (BT-886) `[HEAL] ... steps into sight of ...` (at most once per 10 seconds) and `[HEAL] ... gives up stepping into sight of ... : <why>` say what the healer did and why it did not. All eleven healer strategy lists carry the action next to "reach main tank to heal"; the role sheet `docs/role-sheets/healer.md` has section 10.
  - Why: Temple of the Jade Serpent proof run, build 77 (12:52 to 12:59, Wise Mari): the Holy paladin logged "cannot heal Otherion at 37 percent: no line of sight (28 to 56.8 yd)" for five minutes and never moved, the run at 10:58 the same at 33 yards. The old walk went to the member's own position, said nothing when the walk was refused, and the module's only sight step was the tank's (BT-204, BT-290). Not built or run yet.
- **Wise Mari phase 1: the adds are picked in a fixed order and reached by path (BT-874, BT-875, BT-876)** (2026-12-02)
  - Summary: (BT-874) `MopTjs::FindLivingWater` ranks every add of the first phase with `MopTjsPolicy::PickAdd`: an add on a group member within 25 yards first, then the waters, then the droplets, the nearer one within each; an add whose walk was refused comes after the others for 20 seconds. It now also takes the droplets that a dying water summons (entry 56658; only 62358 was known). (BT-875) The walk to a water out of sight is `ReachCombatTo` (by path, with the validated-path fallback of BT-858) instead of the straight step of `MoveTo(water, distance)`, which ended over the pool. (BT-876) `[TJS] <bot> living water: ...` lines, once per 10 seconds per bot, list every add in range with its distance, line of sight, health, victim and the generic rule's reason, and say when a walk was refused.
  - Why: Temple of the Jade Serpent, build 77 (12:52 to 12:59): the first water died at 12:53:57 and its three droplets at 12:54:52; the second water attacked the healer from far away at 12:54:13 and was never hurt; from 12:54:58 the group stood still for five minutes (tank and healer at the first fountain, the other two on the north rim) and the step ended with `the boss fight lasted 419s without a kill`. No hazard line came (the hazard fixes of build 77 held: no deaths), so the stall was the add handling.
- **Queued group calls: the finder leave at a battleground accept, bots between maps, the exit, repeats (BT-869, BT-871)** (2026-12-02)
  - Summary: (1) The finder queue a bot leaves when it accepts a battleground is read on the spot and the call is queued only for a role check, a queue or a proposal; it goes by guid, because the battleground teleport that follows takes the bot out of the world at once and the call used to find nobody. (2) A queued group call finds its bot with `ObjectAccessor::FindPlayerInOrOutOfWorld`, so a bot between maps reads as `NotInWorld` (the rule is now reachable and tested) and no longer as logged out; a leave, a leave after a match and the answer to an invite wait for it, 100 runs at most (one run per world tick), instead of dropping, since an unanswered invite stays pending for good; a party build and an invite are dropped and asked again by the AI. The finder leave needs no map. (3) The pending set is never destroyed, so the processor's destructor can release reservations at exit. (4) Every call is held back while the same call waits (an invite per invited player, an answer to an invite, a finder leave), and the guild invite action says its invite line once. (5) `LeaveFarAwayAction::isUseful` is false while a leave waits, and the finder teleport leave says "I can't get in, sorry" inside the queued call.
  - Why: Pre-build review of the group call queue: with two map threads every bot entering a battleground logged `[GROUPQ] ... dropped: the bot logged out` and never left the finder queue, a bot that far-teleported earlier in the tick lost its invite answer for good, the exit could touch a destroyed set, and a backlog would have let the same invite and its chat line repeat.
- **Group changes of bot AI are made on the world thread (BT-869, BT-871)** (2026-12-02)
  - Summary: With more than one map update thread (`MapUpdate.Threads` above 1), a group change that bot AI asks for on a map thread is queued on `PlayerbotWorldThreadProcessor` and made on the world thread in the same world tick, after the maps finished (`GroupCalls::Submit`, `src/Manager/GroupCalls.h`; rules in `src/Utils/GroupCallPolicy.h` with tests). The queued call carries the bot's guid, the guid of the group it was in and a closure of guids and values; on the world thread it finds the bot again, drops itself with a `[GROUPQ] <call> of <bot> dropped: <reason>` line when the bot logged out, is between maps, lost the invite it was going to answer, joined another group since, or (for a party build) is in combat, in a battleground or in a dungeon, and otherwise runs the work, which reads every other player and the group again. Covered: leaving a group (`LeaveGroupAction::Leave`, the finder manners leave in `LfgMannersAction.cpp`, the finder teleport leave in `LfgActions.cpp`), inviting (`InviteToGroupAction::Invite`, so the "join", "invite nearby" and "invite guild" actions), answering an invite (`AcceptInvitationAction`: the goal check, the accept or decline through `HandleGroupInviteResponseOpcode`, the reset and the greeting), the rated arena party (`BGJoinAction::Execute`: the pick of the bots, taking them out of their groups, the new group, the adds and teleports, then the queue join) and the rated battleground raid (`BgRatedBg.cpp`: gathering and leaving after the match), and the finder queue left at a battleground accept (`BGStatusAction`). A leave or a party build asked again before the first ran adds nothing (no second goodbye, no second party). With one map thread, and for callers already on the world thread (manager ticks, GM commands, the `.botscenario` group setup), the work runs at once as before. Not in this change: group target icons, member flags, ready checks, loot rolls and instance resets that bot AI sets on a group (BT-873).
  - Why: The core's `Group` has no lock and the finder's group scripts (`LFGGroupScript::OnAddMember`) insert into the finder's maps unlocked, while the core marks the group invite answer as world thread only (`PROCESS_THREADUNSAFE`); the bots called these from every map thread since the two-thread run began (ledger BT-869, BT-871, pre-build review of d35bf6d).
- **Wise Mari: the bottom Hydrolance blast is a hazard, the avoid step no longer freezes the group (BT-859, BT-860, BT-861)** (2026-12-02)
  - Summary: (BT-859) The bottom side of Hydrolance now counts as a ground hazard: ten circles of 8 yards on the stalkers along the north rim of the lower pool (`MopTjsPolicy::HYDROLANCE_BLAST_BOTTOM`, spell 106267); the safe-point search tries up to 64 candidates (it stopped at 12, fewer than the 16 bearings of its first ring); the avoid action writes a `[TJS] <bot> stands in a hazard ... safe spot ...: <what happened>` line every 4 seconds. (BT-860) When `MoveTo` refuses the avoid step because its own height search or path test found nothing, the bot walks the checked step itself (`MopTjsPolicy::RefusalAllowsDirectStep`). (BT-861) The movement multiplier that silences every other walk while a bot can escape a hazard lets the other actions walk for 3 seconds after an avoid step failed (`AvoidSilencesMovement`).
  - Why: Temple of the Jade Serpent, build 76 (Wise Mari, 10:56 to 11:00): the group stood on the rim at the first fountain, in Sha Residue (106653, 8 to 9 thousand a second each, about 60 seconds) and in the left Hydrolance lane, and never walked to the next Corrupt Living Water; the leader and the hunter died on the north rim to the bottom blast (106267, 51k to 134k a hit, not modelled), and the healer had no line of sight to the leader. A refused avoid step with a multiplier that silenced all other movement fits a group that does not move for three minutes.
- **A reach refused by the height search walks the validated path instead (BT-858, BT-846)** (2026-12-02)
  - Summary: When `MovementAction::ReachCombatTo` has a complete path to its target (type NORMAL only, passing every walkability check, no closed door, no water on the way) and `MoveTo`'s height search refuses the walk to the shortened end, the bot walks the points of that validated path itself, ending exactly at the wanted distance (the last segment is cut there, not at the next path point; `MovementAction::WalkValidatedPath`, rules in `src/Utils/ReachFallbackPolicy.h`). It never runs for an incomplete path, a shortcut, a vehicle, a flying or swimming bot or in a battleground. A walk that does not bring the bot 2 yards closer within 5 seconds, and a path that was refused (gate, water, door), stop the fallback for that target for 20 seconds; a walk of another target or older than 10 seconds is not measured against a new one. One line per target and 20 seconds: `[PULL]` or `[CC] bot=... reach-fallback gate=<gate> to=x,y,z points=N`.
  - Why: Utgarde Keep proof run (build 74): the tank in sight of its mark at 37.7 and 49.4 yards (navmesh connected by 4 and 6 polygons) was refused four times by the height search and held 45 seconds each time, although the path to the mark was valid; the owner decided on 2026-12-02 to walk the validated path while the gate of the refusal is still being read.
- **A second healer no longer holds the tank's pull for its mana (BT-855)** (2026-12-02)
  - Summary: In a group with two healers the healer that did not queue as healer (or, when both queued alike, the one with the higher guid) waits for the pull like a damage dealer: the 50 percent bar, held for 20 seconds at most; the first healer keeps the 70 percent bar for every pull, and every healer keeps it for a boss (`MarkPullPolicy::OutranksAsHealer`, `ManaWaits`). A `[MARKPULL] ... waits` line ends with the blocker's mana (`mana=N`).
  - Why: Temple of the Jade Serpent run of 2026-12-02 (build 74): the holy priest queued as damage held the first pull 3 minutes ("francele mana 40 percent") and the third for 2 minutes 45 seconds ("tank did not pull") with the holy paladin as the group's healer; her mana climbed to 65 to 69 percent and stayed below the healer bar of 70.
- **Why a caster does not drink is in the log (BT-856)** (2026-12-02)
  - Summary: `[DRINK]` lines, once a minute per bot, say that a caster below its drink threshold does not drink because the leader is more than 25 yards away or a group member is in combat, that it sits down to drink, and which drink a bot could not use (`DrinkAction`).
  - Why: The Jade Serpent healer stood at 40 to 69 percent mana for minutes without drinking and without a line (no drink in the bags would have said so; no line came), so the cause could not be read from the log.
- **A refused walk names the check that closed the path (BT-853, BT-846)** (2026-12-02)
  - Summary: When the height search of `MovementAction::MoveTo` finds no walkable path, the refusal reads `no ground height or no path found near the spot (<gate>, type 0x<bits>)` with one gate from a short list (no ground height at the spot, no path built, navmesh has no way, path too long, bare shortcut, shortcut through water, shortcut on a map that refuses it, segment through the air, under a floor or through the terrain); the walk with an exact waypoint says the gate after `path not walkable`; a branch that was ever added without a reason now reads `move refused without a recorded gate` instead of the old bare `move refused`. The gate names live in `src/Utils/PathGatePolicy.h` with a test.
  - Why: The 800 bare `move refused` lines in `Server.log` are all from before build 74 (the last one is 2026-12-02 01:21, the tags went in on 2026-12-02 01:32, build 74 was deployed at 03:44); build 74 already tagged every refusal, but its tag for a tank in sight of its mark at 37.7 and 49.4 yards in Utgarde Keep (four `[PULL]` lines, a 45 s hold each) still covered four different checks. The next run says which one.
- **A controller without sight looks for another angle; a refused walk names its reason** (2026-12-02)
  - Summary: A controller that has stopped at its mark's aggro standoff (aggro radius plus 4 yards) without sight now searches, once every 10 seconds, for a spot on rings between the standoff and its spell's distance that sees the mark (the same ring search the tank uses to pull a mark it cannot see), outside the aggro radius of every sleeping creature along the path, and walks there. The reach action's `why=` now names which check of the shared walk refused it (movement not allowed, duplicate move, waiting for the last move, door retry, no walkable path, no ground height, destination is where the bot stands) instead of "move refused" (BT-840).
  - Why: Build 73 in Utgarde Keep: the hunter walked 51.9 to 26.3 yards toward her mark without sight and stayed there, since the walk only closes the distance and sight needed another angle; the mage stood at 44.6 yards with sight for the whole wait with `why=move refused`, and nothing said which of the walk's checks refused.
- **A `[CC] <bot> watch` line says why a controller has no duty (BT-840)** (2026-12-01)
  - Summary: While a control mark stands in a five-player group, every group bot writes one `[CC] <bot> watch moon=<verdict>; square=<verdict> | cc combat= nc= state= active=` line every 3 seconds from its AI update (not from a trigger), with the first condition that fails for each mark (mark not found, not a possible target, not safe, no bot can control it, another bot controls it, mine) and whether the bot has the `cc` strategy on the combat and the non-combat engine.
  - Why: Build 72 wrote no `[CC] duty` or `reach` line for a controller before the pull (Utgarde Keep, 23:37:54 to 23:38:18, two marks, 24 seconds) although build 71 wrote one every 3 seconds, and the duty value writes its line only when a trigger asks for it, so the logs could not tell a controller that was never asked from one whose duty was refused.
- **A far hand-in trip starts only when a flight path the bot knows covers it, behind a switch** (2026-12-01)
  - Summary: With `AiPlayerbot.QuestFarTripsNeedFlightPath = 1` a random bot sets out on a hand-in trip that is far (`AiPlayerbot.QuestFarHandInYards`, 2,000 by default, or another continent) only when its own taxi mask covers it: a known node within 400 yd of the ender, a known node it can start from (within 1,500 yd of the bot, or up to 2,000 yd away on the straight way to the ender) and known nodes joining the two (the hops of the flight network, each target known); over the sea the boat or zeppelin route `RoamTransport::CrossMapRouteKnown` already asks for, plus a known node by the ender. Otherwise the hand-in waits until levelling brings the bot closer or it learns the path itself; no flight path is given. One `[QUEST] <bot> waits for a flight path to hand in <id> <quest>: <yd away | on another continent>, to <ender>` line per bot and quest and half hour. The flight network is read once from the data files, the answer is remembered per bot and ender spot for 5 minutes or 300 yd of walking. Pure rules in `FarTripFlightPolicy.h` with tests (covered, not covered, gap in the chain, on the way, across the sea, switch off); a full quest log (20) tries the trip anyway, as the deferral does (owner, 2026-12-01); default 0 (BT-791).
  - Why: Far trips ended in a hand-in 2 percent of the time in the first hour of build 71 (94 ended, 2 hand-ins); the owner decided on 2026-12-01 that this rule goes on only if build 72 does not bring the far-trip failures under 60 percent, so it ships off and changes nothing until then.
- **The profession and crafting errands are drawn, walked and paid for at a useful rate** (2026-12-01)
  - Summary: A bot with a profession of its pair to learn draws the wandering status with weight 60 (was 10) and may draw it with no NPCs around; a bot with a recipe to craft draws it with weight 30. The walk to a trainer reaches 4500 yards (was 1500) for up to 15 minutes, the wandering status lasts that long for a bot on the walk, and such a bot is active every tick instead of 1 slot in 10. A search that finds no trainer on the map waits 30 minutes (was 6). The first rank is paid from the bot's own money instead of the money above the reserves. A bot with a recipe to craft and no station or corner in reach walks to the nearest innkeeper on its map (one walk per 20 minutes) and the crafting errand is chosen there. Pure rules in `ProfessionTrainerPolicy.h` with tests (BT-811).
  - Why: Build 71 showed 11 craft lines and 2 profession lines in 60 minutes with 500 bots: the errands only run in the wandering status (about 7 percent of the draws, 10 percent of the time active), and the trainer walk gave up at 1500 yards (`docs/economy/profession-skillup.md` section 9).
- **Forge fires and other effect doodads are not doors to the bots** (2026-12-01)
  - Summary: A closed door-type object now blocks a bot's path only when the ray that hit cuts that object's own collision model (the core's `GameObjectModel::intersectRay`), not when the hit lies inside its display box, and never when its name or its model's names an effect (fire, flame, forge, steam, torch, beam, FX) without a barrier word (door, gate, wall, portcullis, field, ring ...). "Fire Wall", "Large Firewall Door", "Flame Walls" and "Fire Field" keep blocking (BT-812).
  - Why: The Utgarde Keep forge fires are door-type objects whose closed collision is a slab 59 yards long; the display box (70 yards) named one of them for a hit 34 yards from its centre, and the tank stood 3 minutes at "closed door 186692" with "reach-failed: move refused" until the proof run aborted at pull 14.
- **Crowd control: a controller out of sight stops at the mark's aggro radius, and says why it does not walk** (2026-12-01)
  - Summary: Out of sight of its mark a controller steps closer only down to the mark's aggro radius plus 4 yards (it used to go down to 12 yards, and once at that distance the shared reach walked it to contact); at that distance it stays and the tank pulls without that control. Spells that reach no farther than that distance (Sap) are not held back. The reach action writes one `[CC] <bot> reach <mob> want= now= los= moved= why=` line every 3 seconds, with the reason the shared reach gave when the controller did not walk (BT-811).
  - Why: Build 71 in Utgarde Keep: the hunter walked 55 to 22.5 yards toward her mark without sight and the group was in combat before the tank pulled; the mage stood at 44.7 yards for 7 seconds in sight of the mark and out of its spell's range, and nothing in the logs said why.
- **Granted profession spells are asked for again when a skill passes a grant value** (2026-12-01)
  - Summary: `BotSkillGrants::Ensure` calls the core's `Player::learnSkillRewardedSpells` for a random bot when its skill value has passed a value at which the profession grants a spell and it was not asked about it (and once per bot and skill): after a gathered node, when a crafting visit is planned and at each pick, and before a disenchant look. The thresholds come from the client data (`SkillGrantPolicy.h`, with tests); an ask that teaches something writes `[SKILLSPELLS]`. The disenchant action's own one-off call is replaced by it (BT-810).
  - Why: The core learns granted spells at login and at rank starts (75, 150 ...) only, but First Aid grants its bandages at 40, 80, 115, 180 and 210, and Blacksmithing, Tailoring and Leatherworking at 500 and above, so a bot that stays online would not learn Heavy Linen Bandage until it logs in again. The earlier census that found no granted spell in `character_spell` was an artefact: the core stores them as dependent spells and never saves them (`docs/economy/profession-skillup.md` section 8).
- **An hourly summary of the gathering of the random bots** (2026-12-01)
  - Summary: One INFO line per `AiPlayerbot.GatherSummarySeconds` (default 3600, 0 off): `[GATHER] summary: window=3600s nodes=N bots=B points=P herbalism=nodes/bots/points mining=... fishing=... skinning=...`. Nodes are counted where the loot pipeline stores a node's loot and where a corpse is skinned (and in the old gather action); the skill points are the rise of the bot's skill since its previous gather. Counters under one lock, no line per bot. Pure window and line in `GatherSummaryPolicy.h` with tests (BT-779).
  - Why: The `[GATHER]` line was DEBUG and gated on a group with a player, so no live check of gathering could read the log; the census of 2026-12-01 needed two skill snapshots to see six rows move.
- **Enchanting bots disenchant the gear they would sell anyway, behind a switch** (2026-12-01)
  - Summary: With `AiPlayerbot.RandomBotsDisenchant = 1` a random bot with Enchanting looks at its bags (at most every 90 s) and, standing still in the open world, casts Disenchant on a weapon or armor that the vendor trip would sell (`BotSale::SelectItemsToSell`, every protection of that trip applies) when it is soulbound or uncommon and the bot's Enchanting skill reaches what the item's level asks; at most 8 items per run and a run every 5 minutes. A tradable rare or epic stays for the vendor trip and the auction. The open loot is taken as a gathered node is; the profession's rewarded spells (Disenchant is learned with the skill) are requested once if the bot lacks the spell. Pure rules in `DisenchantPolicy.h` with tests; one `[DISENCHANT]` line per finished run (BT-780).
  - Why: 29 percent of the profession slots are Enchanting and no random bot disenchants, so none has dust for its recipes or the auction house; the census found no Enchanting bot that knows Disenchant (spell 13262).
- **Crowd control picks a mob that stays with the pack** (2026-12-01)
  - Summary: The tank no longer marks a creature that walks a waypoint path or moves (nor a formation member whose leader walks) for crowd control, and among the rest it takes casters first and then the mob nearest the centre of the standing pack, not the one farthest from the skull. The control wait keeps its clock through a patrol hold (the marks stay, nothing restarts): a control that has not landed by the cap is dropped even when a hold passed in between (BT-797, BT-798).
  - Why: The Underbog pull of 2026-12-01 marked a patrolling bat 12 yards from the skull and it left the mage's range; in Utgarde Keep the wait of 8 seconds ended before a 11 second patrol hold, and restarting it after the hold would have kept the group standing 8 more seconds in front of the patrol with controllers that had cast nothing.
- **A random bot walks to a profession trainer to learn the pair it was given (with the first-rank switch)** (2026-12-01)
  - Summary: With `AiPlayerbot.RandomBotsEarnFirstRanks = 1` a random bot whose stored profession pair is not learned, with a primary slot free and 10 copper to spare, takes a profession errand (`ErrandPolicy::Errand::Profession`, after the class trainer and before mail): in town it goes to the nearest trainer within 200 yards whose list teaches it that first rank now; with none in reach it walks up to 1500 yards on its map to the nearest friendly one (an index of the trainer spawns, built once), and the town errand takes over near it. The existing training trigger buys the rank with the bot's own money; one `[PROFESSION]` line per errand, walk and purchase. Tries are 6 minutes apart. Pure rules in `ProfessionTrainerPolicy.h` with tests; `docs/economy/profession-skillup.md` section 6 lists the trainers that serve each faction's towns (BT-778).
  - Why: The switch alone leaves new bots without a profession until they happen to pass a trainer; the data has trainers for both factions in the starting towns and capitals (shared trainer lists with negative spell references), so the walk is what the bots were missing.
- **Random bots craft to raise their profession skills, behind a switch** (2026-12-01)
  - Summary: With `AiPlayerbot.RandomBotsCraftForSkill = 1` a random bot in town that knows a recipe which still gives a skill point and carries its reagents takes a crafting errand (`ErrandPolicy::Errand::Craft`): it walks to the station the recipe needs (a cooking fire, an anvil or a forge near town folk) or to the inn for a recipe that needs none, casts the surest recipe (orange before yellow before green, fewer reagents first, the lagging skill first) for up to 30 casts or 150 seconds, and leaves; the next visit comes 8 to 15 minutes later. The core takes the reagents and gives the skill point; only plain item recipes count (no enchanting of a target, no transmutes), Mining's smelting included. Pure rules in `SkillCraftPolicy.h` with tests; the recipe index, trigger `craftable skill`, action `craft for skill` and strategy `craft skill` extend `BotCrafting`; one `[CRAFT]` info line per finished visit. Default off (BT-776).
  - Why: The census of 2026-12-01 (`docs/economy/profession-skillup.md`) found 76 percent of Blacksmithing, 74 percent of Enchanting, 68 percent of Cooking and 59 percent of First Aid bots at skill 1 at any level, while gathering skills rise normally: bots never craft, though about 150 carry what a recipe needs.
- **Random bots can earn their first profession ranks instead of getting them from a plain trainer (switch)** (2026-12-01)
  - Summary: With `AiPlayerbot.RandomBotsEarnFirstRanks = 1` the free trainer sweep teaches a random bot no trade skill spell, whatever kind of trainer lists it, and random bots walk to unclassed profession trainers (the one that lists the apprentice spells) and pay there. Pure rules `SweepMayTeach` and `ProfessionTrainerFor` in `BotProfessionProgress.h` with tests (BT-778). Default off.
  - Why: All 232 random bots created since the BT-197 fix know Apprentice Blacksmithing and Enchanting at skill 1, whatever pair the factory chose: the sweep skips trainers cached as "trade skill", and the cache sets that only for a trainer with a learn-spell effect, so the apprentice trainer (skill-step spells) was swept for free (`docs/economy/profession-skillup.md` section 2b).
- **A crafting visit tries the next kind of recipe when the town lacks the station** (2026-12-01)
  - Summary: The visit plan lists the stations the bot's recipes need, best skill point first (`SkillCraftPolicy::OrderedFoci`), and the errand takes the first one the town has (the nearest cooking fire, anvil or forge near town folk), or the inn for a recipe that needs no station (BT-776).
  - Why: A bot whose best recipe needs an anvil would otherwise skip the visit in a town without one, though it could make bandages at the inn.
- **First Aid bots keep their cloth** (2026-12-01)
  - Summary: `PROFESSION_FIRST_AID` joins the professions whose materials the vendor trip keeps (cloth, up to 60 per item), so a bot that makes bandages is not sold out of its cloth (BT-777).
  - Why: Cloth was kept for tailors only, though 441 bots have First Aid and 262 carry cloth.
- **Terrace of Endless Spring raid strategy** (2026-12-01)
  - Summary: A strategy `mop-toes` for map 996 on the two normal difficulties (10 and 25 players), one trigger and one action per mechanic plus six multipliers. Protectors of the Endless: kill order Kaolan, Regail, Asani, Corrupted Waters first with the damage dealers inside its Purified radius, Cleansing Waters removed by an offensive magic dispel, Lightning Prison dispelled behind the heals, Defiled Ground left, no area attack through two protectors once one is below 20 percent. Tsulong: Dread Shadows stacks cleared in the Sunbeam in turns, Unstable Sha first, healers in front of him by day healing him (critical members first), the tank walking the Embodied Terror 20 yd out, no harm on him by day. Lei Shi: all walk towards her during Get Away!, spread and area attacks on the clues within 10 yd while she hides, the Animated Protectors with the two tanks swapping at each Protect. Sha of Fear: behind the Wall of Light when the breath is due, the shrine crossbowmen, a defensive against Thrash. The decisions are pure functions in `src/Utils/ToESPolicy.h` with 37 unit tests; `docs/raids/terrace-of-endless-spring.md` names the source of every rule and checks every id (the Unstable Sha is 62919, not the 62962 marker of the script header).
  - Why: The raid had no bot strategy. The owner asked for the strictest standard: every mechanic follows checked sources (Wowhead MoP Classic, warcraft.wiki.gg, the boss scripts, Spell.dbc), a mechanic the script does not cast gets no rule, and the rules follow the lessons of the Outland dungeons (multipliers stop only actions on the protected target, movement only while the danger is real, critical members first, no knowledge a player lacks).
- **Feature list names the far hand-in rules** (2026-12-01)
  - Summary: `docs/FEATURES.md` has a row for the far hand-in wait and the shared far trip book, with their switches (BT-786, BT-787).
  - Why: The public feature list names every feature the module has.
- **Far hand-in trips that cannot reach an ender close it for all bots** (2026-12-01)
  - Summary: A hand-in trip of 2,000 yd or more (or over the sea) that ends because the bot could not get there (stuck on the way, stood still, the walk or the wait for a transport failed, no route to the continent) counts against the ender's spawn in a book shared by all bots. After 3 such trips with no far hand-in between, no bot starts a far trip to that spawn for 3 hours; the first trip after that is a try, and one more failure closes it again. A far hand-in clears the count. Bots near the ender are never held, and a quest with another ender spawn takes that one. One `[QUEST] far trips to ... are closed` line per closure. Pure rule in `FarTripBook.h` and `QuestHandInPolicy::NearestOpenSpawn` with tests; `AiPlayerbot.QuestFarHandInBookEnable` (default 1) (BT-787).
  - Why: 82 ender spawns had three or more failed trips and no hand-in in the 9.5 hours after build 70 (567 of the 1,279 give-ups): Thassarian 56 give-ups in 61 trips, Gidwin Goldbraids 24 of 27, Nyse 16 of 19, each bot proving the same road closed on its own. Replayed on that log the rule holds back 217 of the 788 failed far trips (17 hours of play) and 3 of the 18 far hand-ins.
- **A far hand-in waits while the bot has other quests in reach** (2026-12-01)
  - Summary: The trip to the ender of a completed quest (2,000 yd or more away, or on another continent) is no longer started while the quest log holds other work in reach (an objective or a hand-in POI within the bot's own 1,500 yd quest search, not waiting in the retry book, not grey). A log of 20 or more quests stops the wait. The bot works the quests around it first and goes when nothing else is left, as a player does. One `[QUEST] ... puts off the hand-in of ...` line per bot and quest and half hour. Pure rule in `FarHandInPolicy.h` with tests; `AiPlayerbot.QuestFarHandInDeferEnable` (default 1) and `AiPlayerbot.QuestFarHandInYards` (default 2000) (BT-786).
  - Why: In the 9.5 hours after build 70 (500 random bots) 549 hand-in trips of 2,000 yd or more ended in 14 hand-ins (3 percent) and 259 trips to another continent in 4 (2 percent), about 75 hours of the bots' play; trips under 500 yd ended in a hand-in 72 percent of the time. The hand-in trip came before every other pick, so bots with quests open around them left for breadcrumb enders thousands of yards away.
- **Crowd control: launcher before the pull, walk to sight, drop what did not land** (2026-12-01)
  - Summary: A hunter with a Freezing Trap duty turns Trap Launcher on out of combat too (any tier) and lays no trap before it is up; the trap reaches 40 yd with the launcher and the hunter walks into that range. A controller that stands inside its spell's distance but cannot see the mark now walks a few yards closer (never inside 12 yd) instead of standing still. The tank waits for a launched trap like for a Polymorph, and at the 8 second cap it drops the mark of a control that has not landed, so the mob is an ordinary target instead of a moon the group ignores. One `[CC] <bot> duty ...` line every 3 seconds shows distance, sight, range, movement and engine of a controller (BT-796).
  - Why: Underbog (build 70) launched the trap 13 and 16 seconds after the mark, in the fight, and in Utgarde Keep nothing was cast in the 24 seconds between the marks and the pull and the group wiped: the launcher was switched on in combat only, the reach action treated a controller out of sight as in range, and an unlanded control kept its mark through the pull.
- **A control that did not land is held after two misses** (2026-12-01)
  - Summary: When the bot's own control cast (Fear, Mortal Coil, a root) goes off and leaves no aura of it on the target, the awareness book counts a miss; two misses of one category on one target within 10 s hold that category on that target for 6 s, and any cast that lands clears the count. The warlock Fear edge and the 1v1 engine's root and slow rows ask `ControlHeld`. Pure rule in `PvpAwarenessPolicy.h` (`NoteCcMissed`, `NoteCcLandedOwn`, `ControlHeld`) with tests (BT-770).
  - Why: In the duel audit rerun a warlock cast Fear four times in 14 s on a Frost death knight that never showed a feared state (`docs/duels/audit-2026-11-30.md`); the diminishing returns book only counts effects that landed.
- **Crowd control before big pulls reaches the controllers** (2026-12-01)
  - Summary: The tank's control marks (moon, square, triangle) now also go up in a group led by a player who set only the skull (a player who set any icon from star to square keeps the plan); a pack of three counts (one control, two for four or more) and casters and healers are controlled first. The `cc` strategy joins the non-combat engine of mage, hunter, rogue, priest, shaman, paladin and druid in a group, so the controllers can cast before the pull; the tank waits up to 8 seconds (was 3) for the controls to show. The marks go when the skull is dead and nothing uncontrolled attacks for 2 seconds, or when the controller is gone, so the group kills the controlled mobs instead of standing idle (BT-715).
  - Why: Every dungeon proof run of 2026-11-30 (Slave Pens, Underbog) cast no Polymorph, trap, Sap or Repentance, and the groups wiped on big pulls: the marking returned at once for a player leader, and the controllers acted on the combat engine only, while the marks are set before the pull.
- **The tank checks where a pull walk ends, and pulls from a quiet spot or waits** (2026-11-30)
  - Summary: Before the tank walks to a mark it cannot reach or see, it counts the creatures outside the mark's pack that the end of that walk would wake (awake or asleep, in sight of the stand, inside their aggro radius plus 3 yards). If there are any it walks to a spot round the mark that sees it and wakes nobody and pulls from there; with no such spot it holds for up to 30 seconds and then pulls as before. The patrol hold also reads the distance from the walk's end, counts the followers of a patrolling pack, and writes one `[PULL] ... action=patrol scan` line per mark.
  - Why: In Underbog the pull of the last Wrathfin room sent the tank into melee reach of a mark it could not see, through patrols and sleepers, and eleven elites joined within two seconds; the patrol hold wrote nothing.
- **Ring of Frost kick: the cast reads as positive** (2026-11-30)
  - Summary: The core flags the Ring of Frost cast (a destination, no hostile target) as a positive spell, so the control check `!positive` kept it filler even with the point around the bot. A ground control now classifies as crowd control before that test (BT-762, follow-up).
  - Why: The rerun of the duel audit on build 68 showed `[PVPINT] ... spell=113724 class=filler ... onus=1 side=1`: the position test worked, the class did not.
- **`.botscenario <bot> logout` for random bots brought online with `login`** (2026-11-30)
  - Summary: The console verb takes a random bot that is not in a group offline (the "add" event is cleared first, so the manager does not bring it back). It refuses real characters, master-controlled bots and bots in a group (BT-769).
  - Why: A test that needs a random bot with the random bots switched off must leave the world as it found it; `login` had no counterpart and the bots stayed online until the next restart.
- **PvP kicks go at the last look that can still land** (2026-11-30)
  - Summary: A kick was planned at 60 to 90 percent of the cast, but a bot looks at a cast once per AI tick (0.5 to 1.1 s in a fight), so the next look after the kick point often came after the cast ended. The first kicker now also kicks at a look when the next look (`TickEstimateMs` of its tier) would fall past the cast length less 300 ms; a backup kicker and a channel keep their wait. Pure rule in `PvpInterruptPolicy.h` (`Due` with a tick estimate) with tests (BT-768).
  - Why: In the duel audit of 2026-11-30 the interrupt rules wanted 50 casts stopped and 9 were: the interrupt action answered "useless" (not yet due) on two or three ticks per cast and the cast was over by the next (Lianden, Edvuun, Eneria, Igzazo, Kionmom, Tyrun).
- **Elemental shaman: the class chain leaves Thunderstorm to the 1v1 engine** (2026-11-30)
  - Summary: The "safe thunderstorm" edge of the caster shaman cast Thunderstorm whenever the target stood within 5 yd, ahead of the engine's reaction time and slip windows, so the engine saw its escape on cooldown. While the 1v1 engine owns the fight the edge stands down (`OneVsOne::ClassChainYields`); the engine's kit (Frost Shock then Earthbind Totem to slow, Earthgrab Totem to root, Thunderstorm to escape) is pinned by a test (BT-767).
  - Why: In the duel audit of 2026-11-30 the Elemental shaman stood within 8 yd for 74 to 88 percent of its duels against melee.
- **Duel audit of 2026-11-30** (2026-11-30)
  - Summary: `docs/duels/audit-2026-11-30.md` records 47 live duels in 22 matchups (levels 53 to 65, random bots, requester switched) with the matrix, the numbers measured before the fixes, seven flaws (four fixed, three open) and the duels to rerun on the build that has the fixes.
  - Why: The owner asked for the duel play to be audited live for slow reactions, spell priorities, range handling, interrupts and crowd control, not only read.
- **The duel requester wakes for the countdown** (2026-11-30)
  - Summary: The bot that requested a duel went to sleep for its out-of-combat tick (up to 3 s, 20 s in a rest area) before the other side answered; when the countdown starts its wait is cut to 600 ms (`DuelPace::CappedWait`), so it is ready at the start like the bot that accepted (BT-760).
  - Why: In the duel audit of 2026-11-30 the requesting hunter and mage had their first action 3 to 7 s after the start.
- **No control cast into diminishing-returns immunity; Fear is booked** (2026-11-30)
  - Summary: The awareness book looked for the aura 5782 after a Fear, but Fear applies the aura 118699 through a triggered spell, so no Fear ever counted toward the diminishing returns; `PvpSpells::AuraIdOf` maps it. The warlock's Fear edge and the 1v1 engine's root and stun rows now skip a category that reached the immune step on the target (a casual bot still disregards it half of the time, as before). Pure rules in `PvpSpellCatalog.h` and `PvpAwarenessPolicy.h` with tests (BT-763).
  - Why: In the duel audit of 2026-11-30 a level 65 warlock cast Fear five times in 13 s on one monk, the last two into immunity (`docs/duels/audit-2026-11-30.md`).
- **Ring of Frost is a control worth a kick** (2026-11-30)
  - Summary: A ground-targeted control cast (Ring of Frost, spell 113724) with its point around the bot counts as crowd control aimed at it in the PvP interrupt rules, so melee kicks (Rebuke, Pummel, Kick) and casters' lockouts answer it. Pure rule in `PvpInterruptPolicy.h` with tests (BT-762).
  - Why: In the duel audit of 2026-11-30 the cast had no target and no mechanic, read as filler and ran to its end in every duel with a mage, with a kick ready beside it.
- **Duel openers: ticks like combat from the countdown, rogue Stealth and Sprint** (2026-11-30)
  - Summary: A bot with an accepted duel decides at the combat pace (500 ms) from the countdown on, instead of the 1 to 3 s (2 to 20 s in a rest area) of a bot out of combat. The rogue class chain no longer tries Stealth in combat (20 to 30 refused casts per duel) and leaves Sprint to the 1v1 engine's speed rule, so it is no longer spent in melee range in the first tick. Pure rules in `src/Utils/DuelPacePolicy.h` with tests (BT-760, BT-761).
  - Why: The duel audit of 2026-11-30 (`docs/duels/audit-2026-11-30.md`) measured the first action of a caster 1 to 4 s after the fight began, with 3 s between AI ticks while a rogue stood on it, and a rogue chasing a Blinking mage with no Sprint left.
- **A far member walks to the leader when its formation place cannot be walked to** (2026-11-30)
  - Summary: Out of combat, more than 30 yards from the leader and standing, a follower whose move to its place behind the leader did not start now walks to within 8 yards of the leader himself, at most every 2 seconds, with one `[FOLLOW]` line per 20 seconds. The `[FOLLOW]` sample line also names `regroup` and `casting`, and a bot that sits without a food or drink aura no longer counts as behind on purpose for the unstuck walk.
  - Why: In the Slave Pens proof run of build 67 the healer stood 44 seconds at 41 yards from the leader, healthy and out of combat, with no log line from the follow, the unstuck walk or the regroup, and the run aborted on "group did not regroup".
- **Healer mana between dungeon pulls** (2026-11-30)
  - Summary: In five-player dungeons healers start drinking below `AiPlayerbot.DungeonHealerDrinkMana` (70 by default), and the tank waits for each healer to reach that value before a marked trash pull. Boss pulls still require 70 percent; other roles keep their thresholds.
  - Why: The owner chose a larger mana reserve for healers before the next pull (BT-734).
- **Cheaper heal when the chosen one would waste mana** (2026-11-30)
  - Summary: When a healer's chain has chosen a direct heal, a scored list of the class's direct heals (paladin Holy Shock, Holy Light, Divine Light, Flash of Light; priest Heal, Flash Heal, Greater Heal; shaman Healing Wave, Greater Healing Wave, Healing Surge; druid Nourish, Healing Touch, Regrowth) may swap it for a cheaper one that covers at least 60 percent of the missing health. Out of combat the cheapest covering heal always wins; in a fight it wins under 40 percent mana, and with mana to spare it wins when the chosen heal would land more than twice the missing health. A member under the critical threshold in a fight keeps the chain's choice, a free Flash of Light (three Selfless Healer stacks) is never swapped, and heals over time, absorbs and area heals are left alone. The estimate comes from the core's own heal numbers, so it follows gear and level. A swap writes a `[HEAL] ... casts spell N instead of ...` line at most every 15 seconds per healer.
  - Why: In the Slave Pens run a Holy paladin cast Flash of Light (37.8 percent of base mana) on members at 91 and 88 percent, which landed 496 and 655 health; Holy Light costs 12.6 percent and Holy Shock 8.
- **Members do not walk back to a corpse while the group moves on** (2026-11-30)
  - Summary: Out of combat in a five-player dungeon behind a player leader, a bot picks and walks to a loot target only while the corpse is within 25 yards of it and the bot is within 30 yards of the leader; a corpse within 6 yards is still taken. A target the group has left behind is dropped without a skip and the bot follows; the drop writes one `[LOOT]` line. Raids, groups led by a bot and bots alone are unchanged.
  - Why: In The Slave Pens proof run three of four bots spent a minute 30 to 107 yards from the leader because they kept a loot target after the group walked on, the leader waited 126 seconds for stragglers on the patrol routes, and the tank's group was strung out along 100 yards of corridor when a pack met the leader.
- **Five Outland dungeon strategies** (2026-11-30)
  - Summary: Added initial boss add targeting, active danger movement and Medivh protection in The Shattered Halls, The Steamvault, The Botanica, The Arcatraz and The Black Morass.
  - Why: Groups need to handle dangerous adds and protect the tank and escort during these encounters.
- **Tank waits for patrols before a marked pull** (2026-11-30)
  - Summary: Before pulling a ready mark, the tank looks at hostile creatures that walk a waypoint path or move and are not fighting. If one is, or within a few seconds will be, inside its aggro radius plus a margin (wider for a boss) of the mark or of the tank, the pull waits until it is beyond that zone. The wait ends after 25 seconds and the tank pulls anyway. Pack members next to the mark and creatures that stand still do not count. Each wait writes one `[PULL] ... action=patrol hold` line at its start and one at its end.
  - Why: In The Slave Pens a pull of a Coilfang Collaborator was joined by Mennu the Betrayer, walking his waypoint path 33 yards away, with Technicians and a Tempest: 15 creatures and a wipe. A player tank waits for the patrol to walk away first.
- **Shadow Labyrinth and Old Hillsbrad strategies** (2026-11-30)
  - Summary: Added initial encounter targeting, positioning, interrupt and escort protection for both dungeons.
  - Why: Bots need to respond to boss mechanics and defend the escort.
- **One-way dungeon drops** (2026-11-30)
  - Summary: Group followers use the shaft to Anub'arak when the navmesh cannot connect them to their leader, walking to the edge and jumping to the lower floor.
  - Why: The shaft is a one-way drop with no navmesh link, leaving followers stranded above their group.
- **Outland dungeon encounter strategies** (2026-11-30)
  - Summary: Added initial encounter handling for The Blood Furnace, The Slave Pens and Mana-Tombs, including Mennu totem priorities, Broggok poison cloud avoidance, Keli'dan nova retreat for all roles, and Quagmirran spreading for clustered ranged damage dealers. Dark Shell and Domination block only actions aimed at the affected target.
  - Why: Bots need role-aware positioning and target choices in these dungeons.
- **Targeted travel link calculation** (2026-11-26)
  - Summary: Administrators and the console can calculate, test and store individual directed navmesh walk links without regenerating the graph; each write is read back and only then used. Navmesh scope state is now kept per thread.
  - Why: Elevator landings need selected walk links without cleanup or renumbering of the live graph.
- **Random bot auction bids** (2026-11-26)
  - Summary: Optional bidding uses purchase budgets and need caps, with per-visit and active bid limits and auction mail collection. It is disabled by default; active records start empty after restart.
  - Why: Needed goods without an affordable buyout can be acquired through normal auction bidding.
- **Tank crowd-control marks before a large dungeon pull** (2026-11-26)
  - Summary: A bot tank assigns up to two control marks to eligible members of a large pack and briefly waits for control before pulling, then clears its own marks.
  - Why: A Scarlet Halls pack overwhelmed a group because its skull-only route did not mark any mobs for the existing crowd-control duty.
- **Auction trips by known flight paths** (2026-11-26)
  - Summary: With `AiPlayerbot.Auction.FlightTrip.Enable` a participant whose visit is due goes to its auction town on its own
    (walking when it is near, otherwise flying the cheapest route of taxi nodes it knows and paying the fares, same map
    only), at most three at a time, with a 20 minute timeout and summary counters. Off by default.
  - Why: Many participants quest too far from their faction auctioneer to walk there on a town trip.
- **Auction errands say what a due bot picks and why it gives up** (2026-11-26)
  - Summary: A random bot whose auction visit is due logs the errand it picks in town with the needs that came first,
    and a bot whose auction errand ends before it reaches the auctioneer logs the distance left and its position. No
    behaviour changes.
  - Why: In the first 40 minutes of the 20 percent rollout three auction trips arrived in town, yet no bot reached an
    auctioneer, and the logs could not show where the visit was lost.
- **Quest trip failures say where and why** (2026-11-26)
  - Summary: Quest give-up lines now end with the map, position, destination, the current leg, the last path type and
    whether a spline runs; the stillness line adds every exclusion it checked, the quest work and phase and the wait
    states; a transport wait timeout names the transport, its dock and the last wait reason. No behaviour changes.
  - Why: In a 13 hour soak only 1 of 540 "stuck on the way" give-ups had a position and none of 418 "stood still"
    ones said what the bot was doing, so the causes could not be told apart.
- **Auction participants by share and level, with trip and listing counters** (2026-11-26)
  - Summary: `AiPlayerbot.Auction.ParticipantPercent` and `AiPlayerbot.Auction.MinLevel` pick a stable share of random bots
    when `OnlyBots` is empty (a named list still wins); visit eligibility and auction trips use the same decision, and
    trips no longer need a name list. The `[AUCTION]` summary now counts trip attempts and rejections by reason,
    auctioneer arrivals, visits, stacks considered and rejected by reason, listings and purchases. Recipe buying and
    bank errands use the same participants (an empty name list used to mean every bot there). Defaults change nothing
    (share 0).
  - Why: A 13 hour soak with seven named bots had no auctioneer visit and no listing, and the log could not say why;
    emptying the name list would have switched trips off instead of opening them to all bots.
- **Auction trips on repair and sale detours** (2026-11-25)
  - Summary: An auction-enabled bot whose visit is due takes its next repair or sale detour to the nearest auctioneer of
    its own faction within 1500 yards (`AiPlayerbot.Auction.TripMaxYards`), at most every 90 minutes
    (`AiPlayerbot.Auction.TripCooldownMinutes`); the trip travels like a quest trip and is abandoned when stuck, never
    teleported; one log line at the start and one at the end.
  - Why: In 3.3 hours the seven trial bots, all out questing, never reached an auction house (visits 0).
- **Quest turn-in log line** (2026-11-25)
  - Summary: Each quest a bot turns in is logged once (`[QUEST] <bot> turns in <id> <title> (level <n>)`), from the
    questing trips as well as from talking to a quest giver.
  - Why: Only give-ups were logged, so completions per bot-hour, the measure of questing health, could not be counted.
- **Temple of Kotmogu leader stances and call-outs** (2026-11-24)
  - Summary: Every 20 s the side's bot leader projects both scores from the public score and picks balanced, hold,
    push or all-in with hysteresis; the side's bots shift their support and hunter split to match, and the leader
    announces a change in battleground chat. Bots call an enemy carrier they see, by orb colour, at a rate that rises
    with their tier; calls expire, and a human's colour report is read too.
  - Why: Roadmap 0.2: the approved playbook gives the leader the score race and the team shared, aging information.
- **Temple of Kotmogu plays its approved playbook, first part** (2026-11-24)
  - Summary: Bots count enemy orb carriers only when a living teammate can see them (the orb owner shown on the map
    stays public); a full side opens 4 orb takers on different orbs, 3 supporters, 2 hunters and 1 flexible, scaled for
    smaller sides, with humans counted but never given a role; a carrier holds the center only while supported and
    falls back on seen danger, returning with hysteresis; no deliberate orb drops; one bot leader per side. Leader
    stance changes and call-outs are still to come.
  - Why: Roadmap 0.2: Kotmogu ran on shared tactics and a random split and read every enemy carrier from the whole map.
- **Temple of Kotmogu playbook, draft** (2026-11-24)
  - Summary: `docs/bg-sheets/temple-of-kotmogu.md`: map facts from the core and the patches with sources, roles by side
    size, opening and mid-game rules, call-outs, class jobs, failure modes, the gap list, tests and the open questions.
    Not approved yet; no code changes.
  - Why: Roadmap 0.2 needs a playbook for every battleground before the bots' Kotmogu play is built and proven.
- **Bank errands that deposit, part 1** (2026-11-24)
  - Summary: A random bot on its bank errand now deposits whole stacks at the banker: profession materials it keeps
    for later (within the existing keep caps) and rare or better items it neither wears nor sells. Quest items, bags,
    consumables, tools, gear it could use and soulbound gear stay in its bags. At most 8 moves per visit; banked
    materials count toward the auction and vendor keep rules; one `[BANK]` line per visit and counters in the auction
    summary. Withdrawals wait for a craft goal. Off by default (`AiPlayerbot.BankErrands.*`).
  - Why: Roadmap 0.3: the bank errand was only a walk and a pause, and bots' bags filled up with things they keep.
- **Crafters buy recipes on their vendor trips** (2026-11-24)
  - Summary: A random bot with a crafting profession that stands at a vendor or repairer on its usual trip may buy one
    recipe it can learn now (skill high enough, not known, sold for gold), paid from the reserve's recipe share, then
    learns it by using the item, as a player does. At most one per visit and three per day; one `[RECIPE]` line per
    purchase and counters in the auction summary. Off by default (`AiPlayerbot.RecipeBuying.*`).
  - Why: Roadmap 0.3: crafters kept a recipe share in their reserve but never spent it, so their recipe books never grew.
- **Trade chatter that names real goods** (2026-11-24)
  - Summary: In a capital city with a human in the zone, a random bot with the trader style may name one of its own
    active auction listings with its buyout in the Trade channel, and a gatherer-crafter may name items it can craft
    (known recipes whose product is in the price table). A world-thread cache follows each bot's listings through the
    auction hooks; at most once per bot per hour and two lines per faction per minute, never in the first 5 minutes
    after login; counted in the social summary. Off by default (`AiPlayerbot.Social.TradeChatter.*`).
  - Why: Roadmap 0.3: city chat should reflect what bots really sell and make, not canned lines.
- **The last soak measurements** (2026-11-24)
  - Summary: The social summary adds the quest-offer pass cost (passes, average and peak ms, candidates scanned) and a
    playstyle census of the loaded random bots; the auction summary adds the largest mailbox backlog a visit found.
    Offer acceptance is not measured: the offer invites a human who already has the quest, so no quest push can be
    observed.
  - Why: The default-on gates need the pass cost on the world thread, the style mix and the mail backlog, not only
    event counts.
- **A diagnostic line for battleground bots that stand still** (2026-11-24)
  - Summary: With `AiPlayerbot.BgIdleLog = 1`, a battleground bot that stays within 10 yd of one spot for more than
    30 s while alive, out of combat and without a stationary duty logs `[BGIDLE]` (at most every 30 s) with its
    objective, target, last movement action and why the move failed (no objective, too far, no ground height, all hops
    rejected). Off by default.
  - Why: Bots were seen idling near their base on node maps, and the logs showed where they stood but not why.
- **The social summary counts the interval, by cause** (2026-11-24)
  - Summary: `[SOCIAL] summary (interval)` now reports each interval's liking changes up and down by cause (group
    time, a finished dungeon, a trade, a duel, guild time, thanks, insults, kicks, ninja looting), how many loaded
    pairs sit at each liking tier, quest offers made and held back by the pair cooldown or the rolling limit, guild
    offers, emote answers and queued store writes, with running totals for offers and writes. Counters are lock-free;
    the default interval is 1800 s.
  - Why: The old line held totals since the start, so a soak could not show whether the features stay active and
    inside their caps over time.
- **Random bots pick the role their level band is short of** (2026-11-24)
  - Summary: A random bot that chooses its first specialization prefers tank or healer when free bots of its faction
    in its finder level window are short of that role (target shares 25 / 20 / 55, at least four free tanks and four
    free healers per band from level 25 to 54). Existing specializations are never changed. Keys:
    `AiPlayerbot.SpecRoleBalance.Enable`, `.TankShare`, `.HealerShare`, `.DamageShare`.
  - Why: The finder often had no free tank in a band, so dungeon groups waited or never formed.
- **Auction soak measurements** (2026-11-24)
  - Summary: The interval `[AUCTION] summary` line reports auction work per world tick (average and maximum ms),
    waiting visits, timeouts, snapshots that hit their cap and the listings they left out (one warning per interval at
    most), and reconciliation totals (deposits returned, sale gold mailed and collected). Bot and human buyouts of a
    bot's listing now reach the sale counters: the core patch 0010 fires the auction script's sale hook on a buyout.
  - Why: The economy can only be switched on by default after a soak shows it stays under 100 ms per tick, never
    truncates its snapshot and loses no gold or items; without these numbers nobody could tell.
- **A log line for every vendor gear purchase** (2026-11-24)
  - Summary: `[BUYGEAR] bot=... level=... vendor=... spent=... money=...` after a random bot bought an upgrade on its
    vendor trip.
  - Why: The purchase was silent, so nobody could tell how often bots really buy and wear vendor gear.

### Changed
- **Skill tier shares are 20 expert, 60 good, 20 casual (ADR 0037 point 1)** (2026-12-06)
  - Summary: `AiPlayerbot.SkillTiers.ExpertPercent` now defaults to 20 (was 10) and `GoodPercent` stays 60, so the casual share falls from 30 to 20 percent. The defaults are named constants in `BotSkillMath.h` and used by `BotSkill.cpp` and `ArenaLadder.cpp`, so the arena ladder's team tier follows the same shares. Tests in `tests/test_skill.cpp` and `tests/test_dps_sheet_policy.cpp`.
  - Why: Owner decision of 2026-12-06: good is the standard that fills the world and expert is the premium tier; fewer bots should play slowly and badly in a group.
- **Tables built on first use, the stance table and the battleground queue reads are safe for several map threads; one raid at a time runs bot AI** (2026-12-01)
  - Summary: For the soak with `MapUpdate.Threads` above 1 (BT-827): the reputation and dungeon tables of the suggest actions, the passive multiplier's lists and the chat prefix table are built once under `call_once` or in the static's own initialisation (two bots on two threads could both fill them); the stance choice table and the custom strategy cache sit behind a mutex; the battleground join code reads a queue's tables under the queue's own lock (the core takes it in `AddGroup` and `RemovePlayer`); bots in a raid update one raid at a time, because the raid strategies keep their encounter state in process-wide tables without locks.
  - Why: Reading every static container of the module for access from bot updates found these as the ones that no lock or thread-local guarded; the rest already had a mutex, `call_once`, `thread_local` or a world-thread-only rule.
- **The startup area lookup for flight masters and innkeepers reads the terrain file and the vmap tile only** (2026-12-01)
  - Summary: `TravelMgr::PrepareDestinationCache` asked `Map::GetAreaId` for the area of every flight master and innkeeper spawn, which creates the spawn's grid (terrain, vmap tile with its models, navmesh tile). `QuickAreaIndex` now reads the terrain file and the vmap tile of each tile once, answers all spawns on it with the core's own rules (`Map::GetAreaInfo`, `Map::GetAreaFlag`; the two deciding rules are in `DestinationAreaPolicy.h`, with tests) and drops both again; the next tile of a map loads before the previous one drops so the map's vmap tree is built once. A self-check runs the full lookup on the first `AiPlayerbot.Travel.VMapAreaLookup.SelfCheckSpawns` (40) spawns and on one spawn per zone whose area came from a WMO; one difference drops every quick answer and logs a warning, so the full lookup serves all spawns as before. A grid that already exists is never touched. Off with `AiPlayerbot.Travel.VMapAreaLookup.Enable = 0` (BT-823).
  - Why: heaptrack of 2026-12-01 put 884 MB at the startup peak and 16.5 s under this loop, for one area id per spawn. The navmesh tile (most of that memory) is not needed for an area at all.
- **A random placement leans mildly toward grids that other bots already use** (2026-12-01)
  - Summary: `RandomTeleportToLocs` draws its destinations in a weighted order (`SpreadWeightPolicy.h`, with tests): a destination in a grid holding three bots or more weighs 1 + `AiPlayerbot.SpreadWeighting.OccupiedBonusPercent` / 100 (default 2), an empty grid 1, so an empty grid keeps a real chance. Off with `AiPlayerbot.SpreadWeighting.Enable = 0`; city draws and bots of levels `ProtectMinLevel` to `ProtectMaxLevel` (55 to 65, the owner's band) are drawn as before (BT-828).
  - Why: 500 bots stood in 242 grids of about 10 MiB each, 196 of them with two bots or fewer (2026-12-01). A simulation of a full re-placement gives about 7 to 8 percent fewer grids (11 to 22 grids, 0.1 to 0.2 GiB); the gain is small and only comes when bots are placed, since a bot keeps its position between restarts and roams from there.
- **One creator table per context class instead of one per bot** (2026-12-01)
  - Summary: Every bot built its own name to function pointer table for each of its about 100 strategy, trigger, action and value contexts (the base contexts, the dungeon and raid contexts and its class context) and for the action nodes of each strategy: about 3,000 entries per bot. A context still fills its table in its constructor, but when its list adopts it (`NamedObjectContextList::Add`, `NamedObjectFactoryList::Add`) the table is swapped for the one process-wide table of that context class (`SharedCreatorTable.h`, with tests); a write to a shared table copies it first. A context no longer stores a null entry for each name it does not know (the list's own index already remembers the answer). The engine's merged action node table adopts the first strategy's shared table instead of copying it (BT-820).
  - Why: Heaptrack of 2026-12-01 (500 bots) put 136 MB under the context constructors, about 35 MB under the strategies' action node factories and tables and about 69 MB under the context lookups (`AiObjectContext::GetTrigger` and the like), about 0.6 MB per bot in all, most of it identical in every bot. Expected: about 0.35 to 0.45 MB less per bot (170 to 220 MB at 500 bots, 280 to 350 MB at 800), to be read off the next trace.
- **Freed heap goes back to the system after the startup wave and every 30 minutes** (2026-12-01)
  - Summary: The world tick calls glibc's `malloc_trim(0)` 10 minutes after the start and then every 30 minutes (`AiPlayerbot.MemoryTrim.FirstMinutes`, `AiPlayerbot.MemoryTrim.IntervalMinutes`; 0 switches it off) and writes one `[MEM] malloc_trim: resident A -> B MiB (released C MiB) in N ms` line. The call runs in the world script, after the map threads finished their update. Pure timer and line in `MemoryTrimPolicy.h` with tests (BT-821).
  - Why: The travel caches create about 600 grids at startup (0.88 GB of navmesh, vmap and terrain at the peak of the 2026-12-01 trace) and bots free two minutes after they leave a grid; with two malloc arenas the freed chunks sit between live ones. In the trace the heap fell from 7.0 GB to 6.2 GB while the process stayed at 6.86 GB resident plus swapped for the whole hour. The first lines of the next run show what it releases; the guess is 0.3 to 0.8 GB.
- **At most 20 bots walk at the full pace at a time** (2026-12-01)
  - Summary: the far walks to a profession trainer or a town keep a bot active in every slot only while it holds one of
    20 places (`FastWalkBudget.h`); other walkers keep the normal pace until a place frees up.
  - Why: a fully active bot costs about ten times the AI work of a resting one, and the reset of 232 bots could have
    sent dozens on such walks at once.
- **Damage dealers, healer damage and hunter pets wait for the tank's first hit** (2026-11-30)
  - Summary: In a five-player dungeon group with a living tank, a damage dealer's damage spell, auto attack and melee swing, a healer's damage spell and a hunter pet's attack wait while the tank has no threat on the target and no member is being hit by it, for at most 5 seconds from the bot's first look at the target. Interrupts, crowd control, heals and buffs never wait. An area spell no longer fires while a creature that nobody pulled stands within 12 yards of the target or of the bot, unless the target is hitting the bot. Between targets of the same kill rank the pick is now the weakest, then the nearest, then the lowest guid, instead of the pointer order of a set.
  - Why: In Slave Pens proof runs the tank's attack start made each marked pull count as engaged in the second of the mark, but its first hit came 2 to 9 seconds later; a non-tank (Hunter's Mark, Holy Shock, the pet) touched the mark before the tank's first hit in all five marked pulls, and Frost Nova and Blizzard first touched Wastewalkers that had not attacked yet. Equal-rank picks changed from tick to tick and from bot to bot.

- **A mark the tank cannot pull says why** (2026-11-27)
  - Summary: "[MARKPULL] ... the mark cannot be pulled" now names the failed check (claimed by another player or group,
    evading, not detected, friendly, not attackable and others); the target check itself is unchanged.
  - Why: In Uldaman the tank waited minutes on Baelog with no reason in the log.
- **README and FEATURES name the new group features** (2026-11-26)
  - Summary: Tank rescues that stay with the group, spreading in sight of the pull, walking to hidden fights, marks
    that fight friendly NPCs and the charge range of damage warriors are listed.
  - Why: The public README and feature list name every feature.
- **Dungeon pull staging spreads the group in sight** (2026-11-26)
  - Summary: Damage dealers and healers choose a spread sight spot while their tank pulls, with role range and safe paths.
  - Why: In Scarlet Halls, a stacked group waited behind a corner without sight of the tank's target and could not help.
- **README and feature list name tonight's dungeon fixes** (2026-11-24)
  - Summary: The README feature table and `docs/FEATURES.md` list the finder's tank level rule, stalled bot runs that
    end and rest their dungeon, leftover bot groups breaking up, ledge recovery and diving to underwater targets.
  - Why: Every feature the module has is named in the README, marked Ready or In development.

### Fixed
- **Bots stop hoarding low-skill profession materials in full bags** (2026-12-11)
  - Summary: with `AiPlayerbot.BotSale.SmartKeep` (off by default in the module, on in this hub), the vendor trip keeps profession materials only for a profession above skill 1, capped by the bag space (materials 6 to 20, food and drink up to twice that), and sells the surplus. Level 30-39 bots were sitting on full bags of eggs and herbs for professions stuck at skill 1, with nothing sellable, so no sale trip ever started and the earning loop stalled.
  - Why: gear realism audit 2026-12-11 (BT-970): full bags block loot, quest rewards and hand-ins; the keep rules are the first cause to fix before buying bags or gear.
- **Kezan bots can click the Defiant Trolls for credit** (2026-12-11)
  - Summary: `SCRIPTED_CREDITS` gains the 14069 row (credit and target 34830, click, `npc_defiant_troll`), so the interact index registers the belt shocker spellclick whose credit the script gives on SpellHit.
  - Why: spell 66306 is a dummy cast with no kill-credit effect, so the index never learned the click and bots abandoned Good Help is Hard to Find after 3 tries (22 bots; the troll is immune to players, so grinding cannot credit). The row self-disables if the troll script name changes. BT-964.
- **Hand-in trips walk a partial path instead of giving up at the first check** (2026-12-11)
  - Summary: `QuestHandInFlightPolicy::Decide` no longer returns GiveUp when the walk is incomplete and no flight route exists; the trip walks the partial path and the stuck machinery judges the rest.
  - Why: flight-master hand-ins (Dungar, Doras and kin) failed instantly with "no walk path and no flight" even a few yards out, because the ender is its own taxi node so no flight can ever be selected for the last stretch (BT-967; the tower mesh seam itself is B-0586).
- **A chat reply survives a decision log that cannot be written** (2026-12-11)
  - Summary: the sidecar decision log drops the one line and warns (file name and error only, never the chat text) when the daily file cannot be opened for appending, instead of failing the chat request.
  - Why: an unwritable log folder turned a chat reply into an HTTP 500 and the player got a rule fallback line instead.
- **Death knight bots without a weapon shop for one; a bot alive at zero health is killed (2026-12-09)**
  - Summary: the gear errand (`AiPlayerbot.GearErrand.Enable`) now counts an empty main hand as the three gaps it needs, so a
    bot that wields nothing goes to a town vendor for a weapon (`GearGapPolicy::ErrandGapSlots`). A new watchdog
    (`BotCheckZeroHealth`, `ZeroHealthPolicy.h`) logs `[ZEROHP]` with the bot's auras and kills a bot that is alive at zero
    health, so it takes the ordinary dead-bot path instead of walking about as "Dead / Corpse".
  - Why: 18 of 66 online death knight bots (14 of the 19 at level 55) had no main hand, because the death knight starting
    outfit holds no weapon; the strikes (Plague, Heart, Death, Rune Strike, Obliterate, Frost Strike, Scourge, Festering,
    Soul Reaper) need one, and the empty slot was one gap, short of the errand's three. Six Blood death knight bots were seen
    alive at zero health 23 times in the core log (2026-12-07 to 2026-12-09); the core kills such a player only on its next hit.
- **A do-quest walk without a position names where its step stopped** (2026-12-09)
  - Summary: the do-quest action counts its runs and records where each run stops (quest giver detour, exploration,
    item fetch, interaction, a POI without a surface height, a complete quest without a hand-in position); when the
    stand-still watchdog ends a walk that never had a position, the bot logs that record (BT-963).
  - Why: 589 walks in four days stood 180 s with no position at all, on quests with a spawned ender and a valid POI.
    The record is taken where the step stops, so reading it changes nothing (no second POI lookup).
- **No Hearthstone back into the closed gnome start** (2026-12-09)
  - Summary: a bot whose home bind lies inside a closed start area (the gnome start in Gnomeregan) no longer plans or
    casts the Hearthstone; the stranded rule takes the exit teleport instead (BT-960).
  - Why: 41 characters were bound inside, so every Hearthstone put a bot back into the pocket BT-952 lets it out of; one
    bot was still level 1 after about 175 hours played.
- **A failed hand-in at the ender names its real cause** (2026-12-09)
  - Summary: at the "ender not found at the spawn" timeout the bot logs one line with the first failed gate read from the
    nearest loaded ender (loaded, alive, phase, visible, reaction, questgiver flag, quest complete, reward allowed,
    interaction reach), and a bot that goes over 100 yd from the spawn after arriving starts the 60 s wait again on its
    return (BT-959).
  - Why: the Bug Squad review found three enders the label called missing (Ogron, Foreman Jinx, Warden Moi'bff Jill)
    standing visible to a player at the spot; the label alone could not say why the bots failed.
- **Bots that run in place are logged, stale moving flags cleared** (2026-12-08)
  - Summary: out of combat and not led by a human, a bot that launches four movements within 6 s without leaving a 2 yd
    spot is logged with its movement generator, master and travel status (one `[RUNINPLACE]` line per bot and minute),
    and moving flags left after a finished movement are cleared and sent to the players around (BT-955).
  - Why: the owner saw bots running in place as he came near them. The review showed that stopping the bot blindly
    would fight follow and chase movement, so the restart case is measured first and fixed once its cause is known.
- **Level 1 bots no longer sent into the gnome start enclosure (BT-952)** (2026-12-08)
  - Summary: the level 1 to 5 camp and teleport hubs use the target of the start area's exit teleport ("Teleport to
    Surface", New Tinkertown) instead of the gnome start position, and a bot stuck in that area with no Hearthstone out
    takes the same teleport while no real player sees it.
  - Why: the gnome start in Gnomeregan joins nothing on foot; 4,455 "[UNSTUCK] ... closed pocket of 521 polygons" lines
    from 2026-11-22 to 2026-12-07 came from bots sent there by the hubs or created there.
- **No grid loads for far zone and water checks (BT-951)** (2026-12-08)
  - Summary: the grind pick reads each cell's zone and water from the travel cache, filled from the terrain files at
    startup; quest giver, camp and hand-in picks use the new shared `TerrainZones` reader. Both keep the exact lookups
    on a grid that is loaded anyway. The train cost walks only the trainers instead of every creature template.
  - Why: at 800 bots every slow AI update ([SLOWAI], 50 to 200 ms) was the status pick, and the profile showed it
    creating the map, vmap and navmesh tiles of far grids just to read a zone or a water level.
- **Hand-in trips give up early only near the ender (BT-950)** (2026-12-07)
  - Summary: `SelectHandInFlight` treats a missing path like an incomplete one: only within 300 yd does it mean the
    ender cannot be walked to; farther away the trip flies if it can and otherwise takes the long walk as before.
  - Why: the path finder's search runs out on long distances; on 2026-12-07 589 of 608 "gives up early" lines at 800
    bots were 300 yd or more away, so bots dropped completed quests the long walk could still reach.
- **Random bot manager timing measures the call (BT-947)** (2026-12-07)
  - Summary: The `RandomPlayerbotMgr::UpdateAIInternal` timer now covers the function scope; the nested bot processing
    sample has its own name.
  - Why: The previous timer included the wait between calls, obscuring the manager's actual work.

- **Equip earned gear from auction mail and fill empty hands (BT-944)** (2026-12-07)
  - Summary: Taking an equippable auction mail item requests the existing equip scan. Empty weapon slots accept items classified for equip even when their score is zero; successful new-rule equips and mail scan requests appear in `[GEARSTAT]`.
  - Why: Mail takes do not send an item push, and a strict score comparison rejected zero-score weapons for empty hands.

- **Gear gap reads items without a required level from their item level (BT-943)** (2026-12-07)
  - Summary: `GearGapPolicy::EffectiveRequiredLevel` estimates the level of a worn piece with required level 0 from its
    item level along the expansions' item level ranges; `GearGap::Read` uses it for `[GEARSTAT]` (avgLevelGap,
    gapSlots) and for the gear errand's very-poor-slot rule. Test in `tests/test_gear_gap_policy.cpp`.
  - Why: many quest rewards and drops carry no required level and counted as level 1, so `[GEARSTAT]` reported a far
    larger gap than the bots carry (a level 60 priest bot wore four such pieces at item level 35 to 52) and the errand
    went after pieces that were fine. Gap readings from this build on are not comparable with earlier lines.
- **Random placement avoids hostile camps (BT-941)** (2026-12-07)
  - Summary: `AiPlayerbot.PlacementDanger.Enable` (default 0) builds, at the first placement, an index of static
    spawns by map, team and 40 yd cell (`RandomPlayerbotMgr.cpp` `PlacementDangerCells`); a revive, periodic or
    level-up placement skips a spot whose cell or neighbours hold hostile guards or service NPCs of the other side,
    elites within 3 levels below the bot or above (by the elites' own level), or creatures at least ten levels above the top of the bot's band.
    Rules in `src/Utils/PlacementDangerPolicy.h`, tests in `tests/test_placement_danger_policy.cpp`.
  - Why: a revived level 57 Alliance bot was placed beside the level 90 Horde flight master in Andorhal and killed on
    sight (owner's screenshot, 2026-12-06).

- **A hand-in trip no longer loses its time to quest givers in a hub (BT-940)** (2026-12-07)
  - Summary: `QuestGiverDetourPolicy::TripAllowsDetour` caps the quest-giver detour at 20 ticks per hand-in trip
    (`MAX_TRIP_DETOUR_TICKS`); after that only the trip's own quest ender may still take the tick, and the trip's
    walk runs. During a trip the giver pick (`ChooseNpcOrGameObjectToInteract`, new `tripDetour` argument) skips givers
    the detour gave up on and, once the budget is spent, every giver but the ender, so a nearer giver cannot hide the
    ender (found by the build review). Test in `tests/test_quest_travel_stalls.cpp`.
  - Why: the per-giver limits (90 s of walking, 3 empty visits) still let the detour move from one giver to the next
    in a quest hub. On 2026-12-06 the "stood still" give-ups had spent 62 to 68 detour ticks (about 3 minutes) with
    the trip's walk never called and the bot not moving (119 of 393 give-ups in 6.4 h were "stood still").
- **Review round 3: a human invite belongs to the party, the inviter is read from its field and only with the tier switches on (ADR 0037)** (2026-12-06)
  - Summary: `BotLfm`: a player counts as invited only while the invite it holds is this party's own group (`player->GetGroupInvite()` is the leader's group or its pending group); the record is kept as long as that holds, however long the invite stands (no 60 second expiry that left a live invite behind) and dropped once the player joined, declined or holds another group's invite, and the finish branch withdraws only an invite that is the party's own. `PlayerInvolved` no longer takes a time. `AcceptInvitationAction`: the real inviter is looked for only while `OwnerGroupRoles.Enable` or `Lines.Enable` is on; with both off the leader is the inviter exactly as before, so nothing of the old behaviour changes. The inviter is read from its field of the SMSG_GROUP_INVITE payload (`GroupInvitePolicy::ReadInviterName`: the position follows from the guid flags and the name lengths, and the payload length must match) and compared whole with the names of the group's leader and assistants; only a payload of another shape falls back to the longest name found among them. Tests rebuild the core's packet.
  - Why: Verification of round 2: an invite record that expired by time could leave a live invite behind, finish could cancel another group's invite, a byte search could pick a name from another field, and the inviter lookup changed behaviour with both switches off.

- **Review round 2 of the tier work: bot parties, the actual inviter, the promotion line and the run count (ADR 0037)** (2026-12-06)
  - Summary: `BotLfm`: only an invite that was sent (`humansInvited`) or a player in the group involves a player; a request that was refused or found the party full no longer restricts bot-only recruiting (`BotLfmPolicy::PlayerInvolved`). Bots that answered the post and bots invited but not yet in are judged again when a player becomes involved and before the recruiting ends (a casual tank or healer is dropped and its invite withdrawn). A casual member steps out only while the party recruits and only when it stands on the leader's map, outside an instance and out of combat (`MayStepOut`); at the end of the recruiting a casual tank or healer still in the group holds the party back while a player is in it, and a player who was only invited is refused politely with the usual whisper (`AtFinish`), so nobody is taken out of a party that is walking or inside. `AcceptInvitationAction`: the dungeon-map test and the decline whisper use the player who sent the invite, found by the name in the invite packet among the group's leader and assistants (`GroupInvitePolicy`, the leader when there is no packet); the core keeps no inviter. `BotVoice::Priority::STATED` needs a player in the group, not a real-player master (a finder group may be led by a bot), and a promotion line the invite path could not say is retried every 3 s for 10 minutes on the world thread (`BotTierLines::Update`); the note stays until it is said. `LfgMannersAction`: the counted instance is kept per bot apart from the manners state (a group change cannot count one instance twice), and a new instance with the same group resets the manners state (`LfgLeavePolicy::StartsNewRun`), so the second run does not say its goodbye at once.
  - Why: Verification of the review fixes found partial fixes: a refused request still restricted recruiting, a casual member could be taken out of a party mid-run, the invite whisper went to the group leader, a promotion in a bot-led finder group could never be said, and a group change or a second run broke the run counting and the goodbye clock.

- **A player's request to join a recruiting bot party was always refused (BotLfm)** (2026-12-06)
  - Summary: `AnswerHuman` wrote the time of the request into the party's list of handled players before `HumanFits` checked the five-minute retry interval against it, so every request found itself 0 seconds old and got "Sorry, I can't take you for this one". The interval is now judged against the previous request and the new one is written down after the check (`BotLfmPolicy::RetryOpen`, tests in `tests/test_bot_lfm_policy.cpp`, including the regression).
  - Why: Found in the review of the tier work: no player could join a party that bots formed in the LookingForGroup channel since the feature went in.

- **A ghost that cannot get into its corpse's instance takes the spirit healer (B-0534)** (2026-12-05)
  - Summary: a ghost outside the dungeon or raid its corpse lies in walks to the entrance and steps in; after 4 refused
    entries (`DungeonCorpseRunPolicy::MAX_ENTRANCE_TRIES`), or 90 s with no entrance or path at all (`NO_ROUTE_SECONDS`),
    it now takes the spirit healer, also inside a dungeon group (the spirit healer action lets it through before the
    30 minute stall rule), and rejoins its group alive.
  - Why: build 82 Terrace test: five dead test bots stood as ghosts at the Veiled Stair graveyard for 12 minutes, the
    entrance refusing them while their "find corpse" action reported success every tick; the owner reported dead bots
    that never came back in Gnomeregan the day before.
- **Bots interrupt normal Whitemane's Heal** (2026-12-05)
  - Summary: the Scarlet Monastery strategy's interrupt list also names Heal 12039 (`SPELL_HEAL_NORMAL`), which normal
    High Inquisitor Whitemane casts after Durand is raised; heroic keeps 36678.
  - Why: the core gave normal Whitemane her own heal (it used the heroic one), so the bots would have let it through.
- **Build 82 review fixes: errand windows, food reading, spot cast aim** (2026-12-05)
  - Summary: (1) An unreached errand is judged by windows of 30 s of play (`LoopGuardPolicy::ErrandStretch`,
    `NoteErrandDistance`): each window compares its own start and end distance, so a detour that goes away and comes
    back nearer is progress, and a gap of more than two windows between samples (a quest giver on the way) gives no
    verdict; an errand younger than 30 s is never judged (`ErrandOldEnough`). (2) The food and drink reading is kept
    only inside the AI tick and read again after the tick's action (`PlayerbotAI::_inAITick`); outside the tick it is
    taken fresh. (3) The cast at x, y, z takes the unit it answers from its caller (`OneVsOneAction` passes its enemy),
    else the current target, and a dead enemy no longer counts as a fight for an eating bot (`FoodRecovery::AimAt`).
  - Why: Step 4b review of the build 82 diff: (1) the nearest-ever distance flagged a bot that walked around a ramp or
    took a quest giver detour, and an errand picked a moment before the status ran out was held without a try; (2) a
    bot whose seated reading was taken before it started eating in the same tick was stood up at once by the stand
    sync, the ticket 210 loop; (3) a one-versus-one ground cast was checked against the wrong unit, and a corpse left
    as the current target let any spot cast stand an eating bot up.
- **The `.botscenario teleport` reason and the group difficulty step cover raids (BT-881)** (2026-12-04)
  - Summary: `TeleportFailReason` and `AlignGroupDifficulty` in `BotScenario.cpp` tested `MapEntry::IsDungeon()`, which in this core is true for five player dungeons only, so on a raid map every refusal read `unknown(not-an-instance-gate)` and the bot's raid difficulty was never set to the group's. The map type tests are now `TeleportGatePolicy::HasInstanceGates` (dungeon, raid, scenario: the maps `MapManager::CanPlayerEnter` checks) and `TakesGroupDifficulty` (dungeon, raid), with tests in `tests/test_teleport_gate_policy.cpp`. The raid group gate in the reason no longer requires a Mists of Pandaria raid, as the core checks every raid.
  - Why: The Terrace of Endless Spring smoke test of 2026-12-04 07:15: four GM summons and four scenario teleports into map 996 were refused, and the reason named no gate. The gate was the core's five instance entries per hour, shared by the four test bots on one account (the core change that lifts it for bot sessions is separate); with this fix such a refusal reads `too-many-instances-per-hour`.
- **Food and drink: one cast rule for every cast path, read once per tick (BT-915 second review)** (2026-12-04)
  - Summary: `FoodRecoveryPolicy::CastAllowed(recovering, groupFighting, Aim)` replaces the separate unit and spot rules: while a bot eats or drinks, a cast goes ahead when a group member within 60 yd is in combat, or when its aim is another unit that is an enemy, an ally in combat or a dead ally. The unit cast (ground spells sent through it, such as Healing Rain, are aimed at the unit at their spot), the cast at x, y, z (aimed at the bot's current target) and `CastSpellAction::isPossible` all use it, so the action's check and the cast agree. `PlayerbotAI::IsFoodRecovering` keeps the hold reading for the AI tick, so the cast checks and the stand sync scan the auras once.
  - Why: Build 82 review: Healing Rain aimed at the bot itself still used the unit rule and was refused at a group pull, and a solo seated bot with an enemy as its target passed the action's check while the cast at x, y, z refused it every second until full.
- **An unreached errand is judged by the last stretch of the walk (BT-925 review 2)** (2026-12-04)
  - Summary: The errand action samples the bot's distance to its target on its own updates (`LoopGuardPolicy::NoteErrandDistance`, quest clock, kept in `WanderNpc::stretchDist` and `stretchSinceMs`). When the errand runs out the target counts as unreached for a bot that is not seated, eating or drinking, or on a break, and either stands beyond interaction range or got no nearer than 2 yd over the last 30 seconds of play (`ErrandStalled`, `ErrandUnreached`). The start-to-end distance (`startDist`) is gone.
  - Why: Focused review of build 81: progress was measured from the errand's start to its end, so a bot that walked 200 yd and then stuck in a navmesh pocket 21 yd from the auctioneer (Koyith) showed progress and nothing was noted; the loop was caught only one errand later.
- **Gone-ender abandon and unreached errands: review fixes before build 81 (BT-931, BT-925)** (2026-12-04)
  - Summary: (1) A quest abandoned for a gone ender keeps its retry entry with the abandon time (`Failure::goneAtMs`) and is held for 24 hours (`QuestEnderGonePolicy::GONE_HOLD_MS`): `QuestRetryWaiting` and `AcceptQuest` refuse it, so a giver still in sight does not hand it out again at once. (2) A visit to the hand-in point counts as empty only when the data puts a spawn of one of the quest's enders (creature or object, any phase) within 60 yd of the bot at the point (`QuestEnderIndex::SpawnNear`, built once with the ender index) and no ender is in sight within 100 yd. (3) An errand target counts as unreached only when the bot got no nearer than 5 yd to it over the errand (`WanderNpc::startDist`), stands, and is not seated, eating or drinking (`FoodRecovery::HoldPosition`) or on a break (`LoopGuardPolicy::ErrandUnreached`).
  - Why: Review of build 81: (1) the entry was erased on the abandon, so a bot whose giver was in sight but not its ender took the quest again, completed it and abandoned it again forever; (2) the hand-in point is a random point of the completion area and the sight search covered only 60 yd, so a big or offset area or a patrolling ender could look gone and a completable quest was dropped; (3) any bot not moving when the errand ran out had the target held, including a bot seated to eat (longer since BT-914) or on a break, and a second trip from the spot could take the stuck teleport on a mailbox or trainer errand.
- **Food and drink: a ground cast at a group fight goes ahead, a refused cast backs off (BT-915 review)** (2026-12-04)
  - Summary: A spot cast (`PlayerbotAI::CastSpell` with x, y, z) of an eating or drinking bot now goes ahead when a group member within 60 yd is in combat (`FoodRecoveryPolicy::SpotCastAllowed`, `FoodRecovery::GroupFighting`), the same rule as an ally in combat for a unit cast. `CastSpellAction::isPossible` answers no for a cast that the food rule would refuse, so the engine passes over the action; a cast refused inside `CastSpell` holds the bot's next decision for 1 s (`REFUSED_CAST_BACKOFF_MS`) instead of repeating on every tick.
  - Why: Build 81 review of the ticket 210 fix: every ground cast (Healing Rain, an area spell at a pull) was refused while the seated bot itself was not yet in combat, and the refused cast repeated every tick (0.1 s with a player leader) until the food ended.
- **Food and drink: a seated bot stays seated until full (BT-914, BT-915, BT-916)** (2026-12-04)
  - Summary: (BT-914) The stand state sync in `PlayerbotAI::DoNextAction` (AC parity: it mirrors a leader who sits and otherwise stands the bot up on any tick that waits less than a second) now leaves a bot seated while it recovers (`FoodRecoveryPolicy::MirrorStand`; recovering is `FoodRecovery::Recovering`: seated, food not yet at full health or drink not yet at full mana, out of combat, the leader within 25 yd). (BT-915) `PlayerbotAI::CastSpell` (unit and spot casts) no longer stands a recovering bot up for a buff, a mount, a self heal or an out of combat top up; a cast at an enemy, at an ally in combat or at a dead ally still goes ahead (`FoodRecoveryPolicy::CastAllowed`); a town errand that ends no longer stands it up either. (BT-916) A `[FOOD] <bot> stopped eating|drinking with N s left at H percent health, M percent mana: combat=... leader=... seated=... moving=... casting=... last action=...` line names any sit that ends more than a second before its aura while the bot still needed it. Pure rules in `src/Utils/FoodRecoveryPolicy.h` with tests.
  - Why: Ticket 210 (Silithus, build 80): bots sat down to eat, stood up and sat down again. The core sits a unit down when the food aura lands and removes the aura when it stands; the item is cast on the next world tick, and on the bot's next idle tick (0.1 s with a player leader, 1 to 3 s for a random bot) the sync stood it up, which ended the food, and the "low health" trigger made it eat another item. AC hid this with the food cheat's action duration, which this module does not use (design decision 0016). The B-0410 fix (ticket 193) held movement only and skipped food while the aura was on, so the stand up still cut every meal short.
- **Loop guard: an auction trip never teleports, the landing must be unseen too (BT-897)** (2026-12-03)
  - Summary: The stand-still recovery and the stalled route walk ended the auction trip before the loop guard ran, so the guard no longer saw it and a second trip from one spot with nobody in sight could teleport the bot to the auctioneer or to a route point on its way. Both callers (and the refused-walk one) now read whether an auction trip was running first and pass it in; `LoopGuardPolicy::TeleportAllowed` (no quest trip, no auction trip, a steady bot) decides, with a test. The teleport also needs no real player near the landing point (`HasPlayerNearby(&landing, ...)`), not only near the bot. The `[STUCK]` line is written after the guard decided, so "hands over to the loop guard" appears only when it tripped.
  - Why: Pre-build review of f3d9712: owner rule, bots reach the auction house by their own flight paths and are never teleported there; a bot appearing next to a player at the landing breaks the unseen rule (BT-019, ADR 0017).
- **Loop guard: a bot stuck at one spot gets out, a held goal that fails again doubles its hold (BT-897, BT-892)** (2026-12-03)
  - Summary: (BT-897) The guard remembers where it tripped (`TripSpotBook::GuardSpot`, four per bot, wall clock; `LoopGuardPolicy::NoteTripSpot`, `ChooseRecovery`). A second stall or stand-still trip within 60 minutes from within 10 yd of the first, whatever the goal, means the bot cannot leave that spot: instead of the pause it takes the stuck teleport to its goal (`StuckTeleportTarget`, so a grind cell lands on the ground) when no real player can see it (BT-019) and its task is no quest or auction trip (BT-210), else the old step aside (a reachable point within 20 yd). Refused walks do not count. The `[LOOPGUARD]` line gains `action=pause|step-aside|unstuck-teleport` (idle 0 and "moves" when the bot does not pause), the `[STUCK]` line says "hands over to the loop guard" when the guard decides. A trip that ends inside the roam trip with the status at idle (a recovery, a failed hand-in) no longer gets a fallback walk in that tick. (BT-892) A goal that fails again while it is held (a walk that began before the hold, or another road to it) doubles its hold from now, up to 2 hours, instead of logging `hold=0m held_before=1`. Five tests, one replaying Iwald's five trips.
  - Why: Build 79, first 3.3 hours: repeats did not drop (stuck loops2+ 25 against 20 in build 78). Iwald stood at (-4517.0,-3488.8,35.1) in Dustwallow Marsh from 11:04 to 13:27 and never moved: each stand-still booked another camp, paused in place and stood still again about 20 minutes later, six times, because BT-895 had replaced the old step aside with the pause; the trips at 11:44:23 and 12:50:50 logged `hold=0m held_before=1`.
- **Step out and healer reach review fixes (BT-909, BT-910)** (2026-12-03)
  - Summary: (BT-910) The step out runs only for a bot whose own path to the leader is neither whole nor merely too long (`SHORT`), as described; a hop without a clear line is allowed only within 3 yd flat and less than 1.5 yd up or down (`StepOutPolicy::BLIND_HOP_MAX_DZ`), so a landing on another floor almost straight below or above needs the clear line. (BT-909) The tank reach check runs only in dungeons and raids (not battlegrounds or the open world); a partial path that ends more than 8 yd from the tank (`HealerReachPolicy::POCKET_EDGE_YARDS`, cut by the polygon limit of the path search) still walks to him, only a partial path ending near him or no path leaves him to the follow (`HealerReachPolicy::TankPath`); a cached "leave him" is dropped as soon as the healer or that tank is in combat (`HealerTankToReachValue::Get`). The `[HEAL] ... leaves ...` line names the path kind and how far its end is from the tank.
  - Why: Adversarial review of fb49dc4: a short blind hop at any height could drop a bot through a solid floor when the leader's partial path ended below it; the bot's own path was never read; the healer check cost a path search every 2 s for open-world groups at 500 bots, left a reachable far tank whose path hit the polygon limit, and its 2 s cache could hold the decision into a pull.
- **A tank on a pocket of navmesh hops out, and the healer stops walking to a tank she cannot reach between pulls (BT-909, BT-910)** (2026-12-03)
  - Summary: (BT-910) The dungeon unstuck action gains a step out (`DungeonUnstuckAction::TryStepOut`, rules in `src/Utils/StepOutPolicy.h` with `tests/test_step_out_policy.cpp`): from 30 s without progress, at most three tries 10 s apart, a bot with no whole path to its leader asks for a path from the leader to itself, which ends at the point of the leader's mesh nearest the bot. When that point lies within 6 yd, at most 1.5 yd up or 6 yd down, has a whole path to the leader, and is either within 3 yd or in a clear line (at eye height or 3 yd up, over a low wall), the bot jumps there, seen or not; the teleport rule is unchanged. Lines `[UNSTUCK] <bot> hops out of a pocket the leader's mesh does not join: ...` and, once per 30 s, `[UNSTUCK] <bot> finds no step out toward <leader>: <why>`. (BT-909) Out of combat (healer and tank), `healer tank to reach` no longer names a tank the healer has no whole path to (`HealerReachPolicy::WalksToTank`, one path search per 2 s check, only while the tank is out of her reach or sight); the follow and unstuck code bring the tank back and she goes with the leader. In a fight the walk is unchanged. Line `[HEAL] <healer> leaves <tank> to the follow: no whole path to him between pulls (...)`, once per 30 s.
  - Why: Shado-Pan Monastery proof run, build 79 (2026-12-03, 11:29 to 11:31): a knockback put the tank Asca on a sunken piece of navmesh (14 polygons, about 1 yd below the floor and 1.7 yd from it) that the floor does not join. Her path to the leader was "no path" for 84 s, the teleport stayed held because the leader saw her, the walk ended at the edge of the pocket and the ledge walk-off spent its two tries on spots of the pocket. The healer Casterrino walked 31 yd toward the leader and back to the point nearest the tank every 7 s for 95 s (the out of combat walk to a tank beyond 25 yd or out of sight). The run aborted with "group did not regroup".
- **Walk loop guard review fixes (BT-891, BT-892 to BT-895)** (2026-12-03)
  - Summary: (1) The two other callers of the roam trip (`MoveFarOnQuestTrip` and the stuck check in `MoveFarTo`) make no fallback walk in the tick the guard paused the bot inside the trip, as `MoveFarTo`'s own calls already did. (2) The dock approach runs only while a ramp point is on the bot's level; with none (in the water under a pier) the old walk to the land point and the dock runs with its own stall timer, and a ramp stall books the ramp step that stalled, not the dock node. (3) The stand-still recovery does not book a goal for a wait the work asked for (`handin_wait`, `interaction_wait`), and (4) books none for statuses without a destination of their own (wander, gather; GO_CAMP and GO_GRIND use their own position, not the left-over `moveFarPos`); then the old step aside runs. (5) A goal once held from anywhere keeps its slot when it fails again from another spot, so its hold doubles as described. (6) A guard trip also fails a running item, interaction or exploration trip (stuck on the way), not only hand-in and auction trips. (7) The `[STUCK]` line says "pauses here (loop guard) and picks a new task" when the guard takes over. Two tests added.
  - Why: Adversarial review of d3d306c: a guard pause could be followed by a walk toward the goal just given up, a bot with no ramp point walked at the platform overhead again (the BT-891 failure) and then had every route through that dock refused, and legitimate waits or stale positions were booked as failed goals.
- **A character's account is looked up once, not by a database query on every activity check (BT-865)** (2026-12-02)
  - Summary: `CharacterCache::GetCharacterAccountIdByGuid` (the compatibility class over `ObjectMgr::GetPlayerAccountIdByGUID`) keeps the answer in a bounded cache (`BoundedCache.h`, 8192 entries, emptied when full, with unit tests); a character's account changes only through the hire command, which now logs the bot out by guid (also a bot between maps or already logged out: its rows, event cache and place in the current bots go either way), writes the row directly and forgets the cached answer, in that order, on the world thread (the logout deletes the bot's AI and Player, so it cannot run inside the bot's own update); a full queue drops the hire before the bot says anything or loses money; a lookup that was loading while the entry was erased does not store its old answer. The core answers an offline character with a synchronous query of the characters database, and `PlayerbotAI::IsInRealGuild` asks for the guild leader's account in every `AllowActivity` check of a bot in a guild (the comment on it says the cache avoids that query, but the class was a plain pass-through).
  - Why: 261 of the 500 bots stand in 19 guilds (2026-12-02). While a guild's leader bot is offline (a break, a re-login), each of its online members would run one blocking query per activity check on a map thread. No guild has an offline leader now (the database shows about 0.5 selects per second), so this closes a cost that waits for the day a leader logs out.
- **A random placement runs on the world thread when bot AI asks for one (BT-864, BT-848)** (2026-12-02)
  - Summary: `RandomTeleportForLevel`, the revive placement (`RandomTeleportGrindForLevel`) and the higher batch placement hand themselves to `PlayerbotWorldThreadProcessor` when called from a map thread (`WorldThreadPolicy.h`, with tests) and run on the next world tick, after the maps finished. The bot AI reaches them from a revive, from the periodic teleport and from the level-up check (`AiPlayerbot.AutoTeleportForLevel`, still 0 here). A placement that was due for an idle bot is dropped when the bot is in a fight or an instance by then (a group is left to the placement itself, which refuses a member and moves a leader, as before); a dropped higher batch placement asks for the regular teleport soon, a full world thread queue asks for the bot again through `ScheduleTeleport` (a higher batch bot asks for the regular teleport, which comes 60 seconds plus a random interval later; the placement is never made on a map thread), every way a higher batch placement can end without placing the bot asks for the regular teleport soon, and the bot leaves combat with its guardians before the teleport.
  - Why: A placement draws its destination from every map of the random bot list and reads that map's zone, area, water and height, which creates its grid and reads its terrain while another map thread updates that map (BT-848). The delay is one world tick, which nobody sees; the switch for the level-up teleport can now be turned on.
- **Every bot question to the dungeon finder goes through one lock (BT-863)** (2026-12-02)
  - Summary: The core's finder manager (`LFGMgr`) reads its player and group data with `operator[]`, which inserts an entry for a guid it has not seen, and it has no lock. Bot AI asked it from every map update thread (`PlayerbotAI::AllowActivity` twice per bot and tick, the finder triggers, the battleground join, the break and the roaming checks), so two bots whose first question came together on two threads could both insert into one `std::map`. Every module call now goes through `BotLfg()` (`src/compat/BotLfg.h`), a pointer that holds one recursive mutex for the full expression (`LockedAccess.h`, with unit tests), and the core's `Player::isUsingLfg` and `Player::inRandomLfgDungeon` are replaced in module code by `BotIsUsingLfg` and `BotInRandomLfgDungeon`, which ask under the same lock. The calls that change finder state through `LfgActions.cpp` were already queued to the world thread; the two that were not (the battleground accept's `LeaveLfg`) and the group changes of bot AI are queued by the entry of 2026-12-02 "group changes of bot AI are made on the world thread" (BT-869, BT-871). The core's own calls (group setup in `Group::AddMember`, `FinishDungeon` from the instance scripts) stay unlocked: a core change would be needed to cover them.
  - Why: With `MapUpdate.Threads = 2` (2026-12-02) the first question of each of 500 bots can land on either thread. A write to a shared tree from two threads corrupts it and the server hangs or crashes later, the way `BattlegroundData[q][b]` did in the w24 hang. The soak of 2026-12-02 ran clean, so the window is narrow, but it opens at every restart, when the bots log in.
- **Melee weapons count as melee damage in the gear weights** (2026-12-02)
  - Summary: the item scorer decides ranged by weapon subclass (bow, gun, crossbow) instead of the core's
    `IsRangedWeapon()`, which on SkyFire is true for every weapon, so melee weapon damage now meets the melee weight of
    each class (BT-852).
  - Why: the same core test that broke leather and mail (BT-851) made melee classes weigh weapon damage at the ranged
    weight; the module now scores correctly on a core with or without the bracket fix.
- **Leather and mail armor can be scored again: hunters, shamans, rogues, druids and monks get armor from the gear picker** (2026-12-02)
  - Summary: The stat collector no longer reads leather and mail armor as a weapon. The core's `ItemTemplate::IsRangedWeapon()` is `Class == WEAPON || SubClass == BOW || ...` with no brackets, so it is true for every armor item of subclass 2 (leather) and 3 (mail); their damage per second was `0 / 0` (armor has no damage and a delay of 0 in `item_template`), which made the whole score NaN, and a NaN never wins a comparison. A weapon-damage bucket is now chosen only for an item of the weapon class that has a delay (`ItemDpsPolicy.h`, with tests); weapons keep the bucket they had (BT-851).
  - Why: `.botscenario <hunter> randomize 87` then `equip blue` left the test hunters Lavinia (87) and Bhurdahr (90) with 7 items (neck, rings, trinkets, back, main hand) and no head, shoulder, chest, waist, legs, feet, wrist or hand piece although they have the Mail and Leather skills; the average item level of 174 locked the Temple of the Jade Serpent (325) for the group. The same score is used to value loot, quest rewards, vendor buys and upgrades, so those classes could not rank leather or mail there either.
- **A bot added to its master's group gets the group strategies** (2026-12-02)
  - Summary: a bot logged in with `.playerbots bot add` reset its strategies before it joined the master's group, so the
    strategies that need a group, such as the pre-pull crowd control duty, were missing; the strategies are now rebuilt
    once the bot is in the group (BT-850).
  - Why: the crowd control watch line of the Utgarde Keep proof run on 2026-12-02 showed `nc=0` for the mage and the
    hunter: 28 marks and no control cast before a pull.
- **Review fixes before build 74** (2026-12-02)
  - Summary: the spot book of BT-831 now records a trip's start with a flag, because map 0 (Eastern Kingdoms) read as
    "not recorded" and left the book off there; the crowd control watch line runs only in dungeons and only when its
    verdict changes; a tank that stepped toward a far mark (BT-844) no longer walks back to the leader for that mark.
  - Why: an adversarial review of the night's changes found the map 0 test, a watch line every 3 s per bot for stale
    icons, and a possible back-and-forth between the scout step and the walk to the leader.
- **A tank near the leader steps toward a mark that is just beyond the range and out of sight (BT-844)** (2026-12-02)
  - Summary: A mark the tank could neither reach (beyond `AiPlayerbot.MarkPullRange`, 40 yd) nor see held the tank for as long as nobody moved: the walk to the leader needs the leader more than 20 yd away (`MarkPullPolicy::WalksToLeader`), so a tank standing a few yards behind the leader did nothing. After 10 seconds out of reach and out of sight, with the leader walk not applying and the mark within 60 yd, the tank now steps toward the mark by path and stops 6 yd inside the range (`MarkPullPolicy::ScoutsTowardMark`, `ScoutStopYards`; trigger `marked target scout`, action `scout for mark`, one `[MARKPULL] <bot> steps toward the mark` line per mark and a `cannot step toward the mark` line every 20 s when refused). From there the pull trigger runs as before: it walks to sight and pulls with the tank's ranged ability. Tests in `test_mark_pull.cpp`.
  - Why: Utgarde Keep proof run on build 73 (2026-12-02), pull 24: the leader marked a Dragonflayer Strategist 37.9 yd from its spot, Asca stood 12.2 yd behind the leader and 49.4 yd from the mark, wrote `the mark is out of reach and out of sight` five times in 2.5 minutes, no `[PULL]` line, no walk, and the run aborted with `tank did not pull`. The pack lies on the same floor 45 yd away by navmesh, so it was never unreachable.
- **A far hand-in trip ends when the shared book closes its ender, and a bot that cannot walk from a spot stops starting trips from it** (2026-12-01)
  - Summary: Three rules on top of the build 72 quest travel, with a `moved=` field (yards from the trip's start) on the give-up line and a per-trip count of quest-giver detour ticks on the `[STUCK]` and give-up lines. (1) BT-830: a far trip whose ender spawn the book has closed since the trip began ends at the bot's next tick (`[QUEST] ... gives up the trip ...: the road to the ender was closed`), as long as the bot is still 2,000 yd or more from the ender or on another map; the ending adds nothing to the quest's stuck count or to the book, and a bot that came within the far distance goes on (`FarTripBook::InFlightMustEnd`). (2) BT-831: a bot whose hand-in trips twice ended with a stuck reason within 30 yd of where they began, from spots within 40 yd of each other, starts no hand-in trip from that spot for 10 minutes of its play (one `[QUEST] <bot> starts no hand-in trip from here` line); a hand-in from the spot clears it; `AiPlayerbot.QuestTripSpotBookEnable`, default 1 (`TripSpotBook.h`). (3) BT-832: the walk along a travel-graph route skips a refused point at most 3 times while the bot has not moved 5 yd, then the stall timer ends the trip (`RouteWalkPolicy.h`). (4) BT-833: the quest-giver detour tick count belongs to one status; it counted from the bot's login before. Tests in `test_quest_trip_spots.cpp`.
  - Why: The build 72 log (2026-12-01 20:54 to 23:34) showed 316 give-ups in 414 trips. Thassarian was reported tried after his ender was closed, but no trip started to a closed spawn: 20 trips to the 23 enders the book closed (Thassarian 6, Nyse 4) had started before the closure and ended after it, one of them 2 hours of wall time after it began. 210 of the 316 give-ups ended within 30 yd of their start and 77 began at a spot where the same bot had already ended a trip without moving (Ocassa 5 times on one Orgrimmar ledge). 18 of 24 runs of route-point skips left the bot where it stood and none of the 46 trips with a skip ended in a hand-in, each skip giving the stall timer 15 s more. The detour tick count read 266 for a bot that had been online for hours, so it could not show whether the detour ate a trip.
- **Pre-build review fixes for build 72** (2026-12-01)
  - Summary: a disenchant run casts its items in turn (the 90 s look gap applied inside a run); a bot that logs out
    gives its fast walk place back; door names match effect words only at the start of a name part ("ember" no longer
    matches "Chamber"); malloc_trim waits while more than 300 MiB is swapped out; the first rank money compares as
    64 bit; the gather action keeps the node's guid instead of a pointer across ticks; a duplicated line removed.
  - Why: the step 4b review of everything merged since build 71 found them before they went live (the gather pointer
    was older: a node that despawned between ticks could be read after it was freed).
- **Quest trips stop standing at a quest giver and at refused route points** (2026-12-01)
  - Summary: (1) The quest-giver detour of a quest walk gives up on a giver after 3 visits that took and handed in nothing, or after 90 s of walking to it, and leaves it alone for 10 minutes, so the trip's own walk runs (one `[QUEST] ... leaves quest giver ... alone` line per giver). (2) A move that the core reports as running but that has not changed the bot's position for 15 s is cleared and recomputed, and the stuck rule sees the bot again (`stale_resets` on the give-up lines). (3) The route walk of a travel-graph trip skips a route point that the bot stands within 60 yd of and has been refused a path to for 15 s, and goes on with the next point (one `[ROAMTRIP] ... walk-skip` line per skip); far points are left to the 120 s stall rule. (4) The give-up and stillness lines now name the exit MoveFarTo took last (`exit=`), how often it ran (`calls=`), the stale resets, the detour ticks and the core's moving flag. Pure rules in `QuestGiverDetourPolicy.h`, `StaleMovePolicy.h`, `RouteWalkPolicy.h` and `MoveFarTrace.h` with tests (BT-789, BT-790).
  - Why: In the quest log of 2026-12-01 (01:30 to 11:08) 168 of 275 "stood still" hand-in give-ups on one map had `path_type=-1`, which means only that the leg, direct or early exits ran (they never write it), not that no path was computed. 22 percent of those bots stood within 3 yd of a quest giver (9 percent of the others), the same spot trip after trip, and 637 route walk stalls ended hand-in and travel trips, 464 of them within 100 yd of the point the bot was sent to.
- **Review fixes for the changes of 2026-12-01** (2026-12-01)
  - Summary: the Terrace Embodied Terror tank action no longer reads Tsulong after his death; the first-rank purchase
    line is decided before the learn, so it prints; a far walk to a profession trainer starts once per wander status and
    only trainers that list a first rank are walk goals; First Aid bots keep cloth only while random bots craft for
    skill; the crowd control duty line is written before the pull or while the control cannot be cast.
  - Why: a review of the day's merges found a null read in a narrow window, a rollout metric that would read zero, a
    walk that could restart every tick at a trainer of higher ranks only, cloth kept with crafting off, and log spam.
- **Roam trips stop waiting for boats the core does not spawn and for docks that keep timing out** (2026-12-01)
  - Summary: The travel graph no longer links the stops of a boat or zeppelin that has no `transports` row (Moonspray 176244, Rut'theran to Auberdine), neither when generated nor when loaded from the stored graph. A dock wait that stays "not-found" gives up after a minute (`transport-missing`) and blocks routes through that transport for two hours. Three dock-wait timeouts at one transport within six hours block it the same way (`transport-blocked` in route validation). The first "no-deck-point" of a wait logs where the deck is (`no-deck-point-probe`). The decisions are in `TransportDockPolicy` with unit tests (BT-788).
  - Why: In the build 70 log 89 dock waits of 12 minutes ended at the Moonspray dock with "not-found", because the boat does not exist on 5.4.8, and 37 more ended at the Orgrimmar elevator 206608 with "no-deck-point". Each wasted a bot's trip for 12 minutes.
- **Siege of Niuzao Temple audit note** (2026-12-01)
  - Summary: `docs/dungeons/pandaria-snt.md` records the check of the four bosses against the scripts of the fork, the spell data and the Wowhead and wiki pages: 19 rows right, none wrong, one missing (the Amberwing Bombard step-off, which cannot be read from an instant missile). No strategy change.
  - Why: The owner asked for every Pandaria dungeon mechanic to be checked against more than one source; this dungeon already used the core's own numbers and the check found nothing to correct.
- **Gate of the Setting Sun: Strafing Run clearance read from the damage spell** (2026-12-01)
  - Summary: The clearance around Ga'dok's lit lane stalkers looked up the radius on the aura 116298, which has none, and fell back to 6 yd plus margin; it now reads the 5 yd of the damage spell 116297 it ticks (6.5 yd clearance). Pure constants in `MopGssPolicy.h` with a test; the full audit of the dungeon is in `docs/dungeons/pandaria-gss.md` (22 rows right, one wrong, one missing: the Acid Bomb step-off).
  - Why: Bots left a lane by more than the bomb reaches and spent the run moving instead of fighting.
- **Shado-Pan Monastery: cones as wide as the core hits them, Parry Stance holds only attacks on Snowdrift, Rising Hate is interrupted** (2026-12-01)
  - Summary: Lightning Breath and Fists of Fury are avoided as 45 degrees to each side plus a margin (were 34 and 42 degrees). The Parry Stance multiplier held every harmful spell and every cure or interrupt cast of every bot, and the stop action dropped any cast in progress, heals included; both now act only on a swing or harmful cast aimed at Master Snowdrift. The bots whose interrupt is ready take turns stopping Taran Zhu's Rising Hate channel (`MopDungeon::InterruptGate`). Pure rules in `MopSpmPolicy.h` with tests, audit in `docs/dungeons/pandaria-spm.md`.
  - Why: The cone angles came from the retail spell data, which this core does not read; the broad hold stopped bots from dispelling, healing, interrupting or hitting Snowdrift's students during the stance; Rising Hate adds Hatred for everybody each second and the channel is interruptible.
- **Mogu'shan Palace: Shockwave cone, Conflagrate spread and axe radius follow the core** (2026-12-01)
  - Summary: Kuai's Shockwave was avoided as a 30 degree cone; the core hits 45 degrees to each side, so the rule uses that plus a margin. Conflagrate is kept 6.5 yd from the carrier (the spread is 5 yd, was 9 yd) and Xin's whirling axes 7.5 yd (their damage radius is 6 yd, was 9.5 yd). Pure rules in `MopMspPolicy.h` with tests, audit in `docs/dungeons/pandaria-msp.md`.
  - Why: Bots stood at the edge of the old Shockwave angle and were launched, and ran further from Conflagrate carriers and axes than the spells reach.
- **Stormstout Brewery: cones are avoided as wide as the core hits them** (2026-12-01)
  - Summary: Ground Pound, Carrot Breath and Gushing Brew were avoided as 35, 20 and 10 degree cones; the core takes every cone-target spell as 45 degrees to each side, so the rules now use that angle plus a margin (Carrot Breath also a lead for its sweep). Pure rule in `MopSsbPolicy.h` with tests, audit in `docs/dungeons/pandaria-ssb.md`.
  - Why: Bots stepped to the edge of the retail angle and were hit by the cone they thought they had left.
- **Temple of the Jade Serpent: Wash Away, Hydrolance blast, Jade Fire and Figments of Doubt** (2026-12-01)
  - Summary: Wash Away is now avoided as the quarter-turn cone the core really hits (plus 0.6 s of the beam's turn) with no height exemption; the Hydrolance ripple lane starts and ends where the pulses land, the blast points of the right and left side are avoided, and the zone stays live 800 ms after the ripples end; Jade Fire pools (Yu'lon's breath and the Jade Serpent wave trail) are avoided; while Bounds of Reality holds the Sha, every fighter that is not a healer attacks the Figment of Doubt closest to bursting, one on a healer first. Pure rules in `MopTjsPolicy.h` with tests, audit in `docs/dungeons/pandaria-tjs.md`.
  - Why: The beam was taken as 12 degrees wide, so bots stood on the edge of a 90 degree cone; the blast hit the melee ring right after the lane hazard ended; Jade Fire was not a hazard at all; figments were left to burst for the whole group (30 stacks, damage on everyone and 10 to 15 percent healing for the Sha).
- **Hunter pet taunt and fight-local damage** (2026-11-30)
  - Summary: Hunter pets disable Growl while another living group tank is present. Spread debuffs and Hunter's Mark require engaged targets near the fight, and Explosive Trap avoids nearby unengaged hostiles.
  - Why: Pet taunts competed with the tank, and distant or unpulled creatures joined Outland dungeon fights early.

- **Retribution and Protection paladins no longer top up members with Flash of Light while a healer is there** (2026-11-30)
  - Summary: The out-of-combat Flash of Light lines of paladins that are not Holy (three triggers: medium, low, critical health) are one trigger, `paladin top up`. With a living healer in reach it answers only a member under the critical threshold; with none it answers a member under the medium threshold, as before.
  - Why: Underbog and Slave Pens runs showed non-Holy paladins casting Flash of Light (37.8 percent of base mana) on members at 51 percent right after a revive, spending the mana the group then waited for.
- **Healers and tanks stop spending the mana pool on blessings and overlapping heals** (2026-11-30)
  - Summary: A paladin's blessing on a member who never shows the aura now waits twice as long after each cast (30 s up
    to 10 minutes, remaining there until the aura is seen or the target changes) and is not started below 60 percent mana. Critical members take priority over the Grievous Wound bonus, and a wounded tank is healed to full. The party heal target skips a member another healer is
    already healing, from the critical threshold up (it was from 65 percent in a dungeon group), so two healers no longer
    cast on the same member together. A protection paladin keeps Flash of Light for a member about to die while a healer
    is within reach, and heals from the low threshold only when none is.
  - Why: In the Slave Pens run of 2026-11-30 (880 mana pool at level 60) Blessing of Might went to the leader 17 times
    (44 mana each) with no aura to show for it, and Flash of Light (37.8 percent of base mana, 332 mana) was cast on the
    same member by the healer and the tank in the same second five times, the second heal landing on a full bar; the
    healer reached 13 percent mana in the last fight and the tank 9 percent.
- **Food and drink recovery** (2026-11-29)
  - Summary: Bots wait for active food and drink recovery, stay seated while it helps, and avoid repeating a food buff already active.
  - Why: Repeated item use and movement interrupted recovery and wasted supplies.
- **Tanks approach undetected stealthed marks** (2026-11-27)
  - Summary: A ready dungeon tank walks toward a hidden stealthed mark until it can detect and pull it.
  - Why: In Uldaman, a stealthed Stonevault Cave Lurker held the marked pull indefinitely.
- **Healers walk back to the tank sooner between pulls** (2026-11-27)
  - Summary: Out of combat a healer walks to the tank when it is more than 25 yards away; in a fight the heal distance
    still decides.
  - Why: In Zul'Farrak a healer stood 35 yards from the tank for 45 seconds between pulls, inside the 38.5 yard heal
    distance, and the group left her behind.
- **Tanks and damage dealers leave a pacified mob for last** (2026-11-27)
  - Summary: Tank and damage target choice ranks a pacified mob (one that cannot attack) below every other attacker; it
    is still chosen when nothing else attacks.
  - Why: In Scarlet Halls the bots chose a pacified, leashed Angry Hound while five Watchmen and hounds killed the group.
- **The tank rescue leash counts the healer as well as the leader** (2026-11-26)
  - Summary: A tank skips a rescue walk only when the attacker is more than 25 yards from the leader and from every
    healer, not when it is far from either one.
  - Why: On build 61 the Stratholme tank skipped rescues of attackers next to the damage dealers and the healer,
    because the leader (the test character) stood back at the route point.
- **Damage dealers no longer break a sheep or hex on a moon mark** (2026-11-26)
  - Summary: The shared crowd-control duty check recognizes a damage-breakable control on a moon mark, as it already
    did for square and triangle marks.
  - Why: All existing control marks need consistent protection in consumers of the shared check.
- **Group members reach hidden fights sooner** (2026-11-26)
  - Summary: Damage dealers and healers seek a sight position after two seconds when a non-tank is attacked or three
    attackers threaten the group, including when the tank is dead. Defend samples skip dead bots and count visible attackers.
  - Why: In Scarlet Halls two damage dealers remained behind a corner while five mobs killed their tank.
- **Warriors charge only next to the tank, and tank rescues stay near the group** (2026-11-26)
  - Summary: Charge and other gap closers need the target within 10 yards of the tank and no unengaged hostile within
    15 yards of it. A tank no longer walks to rescue a member when the attacker is more than 25 yards from the leader or
    a healer, or when the walk passes unengaged hostiles; it uses ranged damage or a taunt instead and logs the skip.
  - Why: In the Stratholme wipe a legal Charge landed the warrior 44 yards ahead next to unpulled packs, and the tank
    followed him into them and died far from the healer (B-0395).
- **Tanks pull marks that fight friendly NPCs** (2026-11-26)
  - Summary: Mark pulls, the hold for the tank and the related checks count a creature as engaged only when it is in
    combat with a member of the bot's group, not when it fights a friendly NPC.
  - Why: In Stratholme the street undead fight the Argent Crusaders the whole time, so the tank never pulled a marked
    pack and the damage dealers opened on it at once (B-0395).
- **Interaction quests wait for shared targets to respawn** (2026-11-26)
  - Summary: When every target of an item, gossip or object objective at a spot is used or despawned for the moment and
    its spawns respawn within two minutes, the bot waits at the spot (up to two respawn intervals, at most three minutes,
    within the trip budget) instead of moving on; a target it acted on can be tried again after one respawn interval.
  - Why: Aid for the Wounded (Coldridge Valley): 22 trips gave up in a 13 hour soak while bots took turns on few
    mountaineers that despawn after each heal.
- **Zeppelin docks at deck level, matched by name** (2026-11-26)
  - Summary: `sql/playerbots/updates/db_playerbots/2026_11_26_00.sql` moves the ten zeppelin dock travel nodes (Orgrimmar,
    Tirisfal, Grom'gol, Northrend) from the zeppelin origin to the deck, matching nodes by name and map instead of id.
  - Why: The 2026_10_15_00 corrections used ids of another node table and never reached the docks; bots walked to points
    about 18 yd in the air (339 transport-walk stalls in a 13 hour soak, Grom'gol among the top clusters).
- **Dead bots in dungeons: rez first, else walk back** (2026-11-26)
  - Summary: Every grouped bot that dies in a dungeon or raid uses the release policy (it was skipped in bot-only groups or
    with the human elsewhere): it waits while a living member can resurrect it (battle rez only during combat) and
    otherwise releases and walks back from the graveyard, with no teleport, entrance or repop shortcuts and no random-bot
    revive; a corpse run gives up only after 30 minutes without progress or one hour in total. Healers are resurrected
    first (replaces the 2026-11-12 humans-first order, tests updated), and bodies anywhere in the instance count.
  - Why: Owner ticket 187 (Stratholme): killed bots never came back from the far graveyard; owner decision 2026-11-26.
- **Damage warriors wait for the tank** (2026-11-26)
  - Summary: In a group with a living tank, an Arms, Fury or non-tanking Protection warrior uses Charge and Heroic Leap only
    on the tank's engaged target or the skull, attacks only those, and keeps Intervene for an attacked healer; solo or
    without a tank nothing changes.
  - Why: Owner ticket 187 (Stratholme): damage warriors charged into packs while the tank pulled and pulled everything.
- **Lowered bots lose riding, mounts and class spells above their level** (2026-11-26)
  - Summary: When a random bot's level goes down (any path through Player::GiveLevel) and when it logs in, it loses the
    riding skills, flying licences and factory mounts (including the configured extra flyers) above its level, its riding
    skill is capped, and the class and specialization spells above its level (of every specialization, not only the
    active one) are removed with the auras it cast with them. `AiPlayerbot.RandomBotSpellIds` now defaults to empty, so no random bot gets Cold Weather Flying for free.
  - Why: Level 8 to 43 bots flew on drakes and low-level priests showed the level 56 Chakra stances: bots lowered from
    level 80+ kept what they had learned (owner screenshots 2026-11-25), and every bot got a free flying licence.
- **Dungeon followers close the gap after a fight** (2026-11-25)
  - Summary: Out of combat in a 5-player dungeon, a follower more than 20 yards from its leader checks again within a
    second and follows with a higher priority, aiming at the leader when its formation point sits at its own feet;
    seated recovery below half health or mana stays while the leader is in sight, casts and loot within reach go first.
  - Why: In three runs a full-health, full-mana follower (twice the tank) stood 30 to 45 yards from the leader for 40
    seconds after a pull.
- **Tanks keep their taunt for a real rescue** (2026-11-25)
  - Summary: The lost-aggro trigger fires only when the enemy is hitting someone other than the tank (not while the
    opening throw is still in flight); a Protection paladin opens with Judgment when Avenger's Shield is not safe or
    ready and keeps Reckoning for rescues; a rescue tries the direct taunt before ranged pickups.
  - Why: In Scarlet Halls a level 29 paladin spent Reckoning half a second after its shield throw, then could not pick
    up the hounds that killed the group.
- **A bot on a break does not stay behind when its group moves on** (2026-11-25)
  - Summary: A solo break ends when the bot joins a group or the Dungeon Finder, and a group break ends once the
    leader is more than 20 yards away (it was 40), leaves the map or logs out.
  - Why: In a Ragefire Chasm run a finder bot kept a solo break at the entrance and stood 37 yards behind the leader
    until the run gave up.
- **Trade chatter bots join the Trade channel** (2026-11-25)
  - Summary: A bot with a trade line joins its city's Trade channel first (the bots' channel joins at login were
    turned off), in the cities where the core lets a player join it; skipped lines log their reason at most every five
    minutes per bot in the social soak log.
  - Why: The trial sent no trade line in two days; besides needing a human in the city, the lines could never reach the
    channel.
- **Quest walks to a transport count only active time as a stall** (2026-11-25)
  - Summary: The stall watch of a walk to a boat, zeppelin, flight master or portal on a quest trip runs on the bot's
    active quest clock, like the other quest timers; other trips keep the wall clock.
  - Why: After last night's fixes quest give-ups fell 23 percent per 100 bot-hours, but "the walk to the transport
    stalled" became the largest reason (5.4 per 100 bot-hours): a bot resting between its activity windows looked stalled.
- **Low-level Mistweaver monks heal sooner** (2026-11-25)
  - Summary: A Mistweaver starts Soothing Mist when a member falls to the medium health threshold (before Surging Mist
    and Renewing Mist are learned it had nothing in that step), and does not start Jab or its melee fallback while a
    group member is low or while it channels.
  - Why: A level 28 Mistweaver healer cast one Soothing Mist in a whole Scarlet Halls fight and the tank died.
- **Auction routing and role poll safety** (2026-11-25)
  - Summary: A bot with a due auction visit takes a higher need (repair, vendor, trainer, mail) first instead of a
    quest giver, a forced auction visit is tried again only after ten minutes, slow auction work is logged at most once
    a minute, and a bot answers a role poll only for the group that polled.
  - Why: A review before deployment found a quest-giver loop and a possible endless walk to an unreachable auctioneer,
    log lines every tick under load, and a late role answer that could land in a new group.
- **Arathi bots stand idle less** (2026-11-25)
  - Summary: A guard above its node's planned count takes its new job instead of keeping the post, and an opening
    attacker moves on to the team's next target once its capture hold has run out.
  - Why: In a 10v10 Arathi Basin the bots stood still about 9 of 24 minutes each; guard surpluses and finished
    capture holds were among the idle decisions.
- **Bots answer the group role poll, so a group with bots can queue** (2026-11-25)
  - Summary: When the core polls a group for roles before its finder join, each bot sets its own group role from its
    spec, as a player picks one in the role window.
  - Why: The core refuses a group's finder join until every member has a role and gives no join result; a group of a
    player and alt bots could never queue (seen with the level 90 test groups for Shado-Pan Monastery).
- **Healers come to a tank that fights out of their sight** (2026-11-25)
  - Summary: A healer takes its line-of-sight path to the tank when the tank is in combat, not only when the healer is;
    a healer or a resurrecting bot walks to a member or body it cannot see instead of stopping at a fixed standoff
    that could move it away again.
  - Why: In a Scarlet Halls run the tank died to six mobs while the out-of-combat healer cast nothing with full mana,
    then spent a minute circling the body before the resurrection.
- **Bots reach the auction house, and its work stays small per tick** (2026-11-25)
  - Summary: A mailbox visit no longer starts the auction cooldown; a bot whose auction visit is due heads for the
    auctioneer; the snapshot reads one listing past its cap to detect truncation instead of paging through the whole
    house; purchase needs are evaluated five per slice; slow steps and ticks are logged; social summaries fall on
    fixed interval boundaries and one is written at start-up.
  - Why: The soak showed no completed auction visit in a day (mailbox visits kept closing the auction window), an
    auction tick of 399 ms, and social summaries missing in about half the intervals.
- **A timed-out dock wait counts as a transport failure for a hand-in** (2026-11-25)
  - Summary: When a bot on a hand-in trip gives up waiting for a boat or zeppelin, the quest gets the transport
    failure retry delay, as a stalled walk to the transport already did.
  - Why: Repeated dock wait timeouts at the same dock (Outland) were retried straight away.
- **Looting and selling safety for the earned gear change** (2026-11-25)
  - Summary: The loot loop stops as soon as an item source (a lockbox, a clam, milling or prospecting) is released by
    the core after its last item; items a quest hands out to be used count as quest items; gear the bot wants is never
    junk because some other quest also lists it; a bag may be bought with the last free slot (it is worn at once);
    the dungeon release wait reads only group members in the same instance.
  - Why: A review before deployment found a possible crash (the loop read the freed loot), quest items and wanted gear
    that could be sold or destroyed, a bag purchase blocked in the case it was meant for, and reads of players on
    other maps.
- **Gilneas attackers reach the far base** (2026-11-25)
  - Summary: In the Battle for Gilneas a far objective is walked in short hops, as in Deepwind Gorge, since the map
    has no waypoint routes.
  - Why: In a 40 minute 5v5 match the waterworks attackers never left their start areas; each side kept its near
    base and the match drew at the timer.
- **Quest walks keep their progress** (2026-11-25)
  - Summary: A new trip to the same spot starts with a fresh stall clock; progress counts while a movement is still
    running and along the current movement leg (a detour can refresh the clock for at most three minutes); trips over
    2000 yards try the travel graph (boats, flights, portals) first; the stand-still watch resets on a task change;
    exploration trips follow the no-teleport rule of the other quest trips.
  - Why: About 1,070 quest walks a day ended as "stuck on the way" or "stood still", some seconds after they started
    because of the previous trip's stall state.
- **Transport walks no longer stall on a moving measuring point** (2026-11-24)
  - Summary: Walks to docks, flight masters and portals measure progress against the current route point instead of
    the look-ahead target; at a dock the timer resets when the bot switches from the land point to the dock node;
    portal and taxi walks record progress before checking the timeout; stalls log the bot, target and route entry.
  - Why: About 430 quest give-ups a day ended with "the walk to the transport stalled", many of them while the bot
    was still closing in.
- **Bots get to loot they can see** (2026-11-24)
  - Summary: After two failed walks to a visible corpse within reach, a bot tries a point just short of it; a walk
    that gets at least a yard closer clears earlier failures, and a walk that stops making progress still gives up.
  - Why: Half of the loot give-ups in a day were within 15 yards with line of sight.
- **Dead bots in a dungeon release after a fair wait** (2026-11-24)
  - Summary: In a dungeon or raid led by a human, a dead bot waits while a resurrection is plausible (a pending
    request, its own self-resurrection, or a living group member who knows a resurrection spell), at most 60 s after
    the group's fight ends and 300 s after its death (`AiPlayerbot.DungeonReleaseWaitSeconds`,
    `DungeonReleaseMaxWaitSeconds`); then it releases and makes the normal corpse run. It accepts a resurrection
    request before anything else.
  - Why: Dead bots waited forever for a resurrection whenever a human led the group in a dungeon, even with no
    healer able to bring them back.
- **Bots keep and wear the gear they earn** (2026-11-24)
  - Summary: A bot no longer skips gear it would wear, or a bag, when its bags are nearly full; with completely full
    bags it destroys its lowest-value junk to make room for such an item. On vendor trips it sells junk first (gray
    items, materials for professions it does not have, leftovers of quests it no longer has) and keeps a free slot,
    and it buys the largest bag it can afford for an empty bag slot. Gear it would wear now or within 5 levels is
    never sold or destroyed. Quest rewards pick the best item for the bot (ties: wearable, then item level, then sell
    price) instead of the first one when all score zero, and two zero-score items compare by armor or weapon damage.
  - Why: Bots near level 20 with about 240 hours played still wore their starting gear: their 16 backpack slots were
    full of materials and quest leftovers and they had no bags, so the loot rule skipped every piece of gear.

- **The flag carrier's escort stays with it** (2026-11-24)
  - Summary: In Warsong Gulch and Twin Peaks the escort and backup (and the taker after a hand-off) keep within the
    escort distance of a running carrier also in combat, using instant casts on the way; the healers the plan sends
    with the carrier follow it in combat too, and keep doing so while both flags are out; mid bots covering the
    carrier's rear may peel the nearest enemy hitting it. Other escorts still stop escorting while both flags are out,
    as before.
  - Why: In a bot-only match seven of eight carriers died 5 to 32 s after the pickup, still in the enemy base, because
    their escort fell behind once a fight started.
- **New random bot accounts are created again** (2026-11-24)
  - Summary: Random bot account passwords are 16 characters, the core's limit, instead of 20.
  - Why: The core refused every new bot account with a 20-character random password ("Cannot create random bot
    account ... (result 2)"), so raising the bot count added no bots once the existing accounts were full.
- **A flag carrier stops chasing targets** (2026-11-24)
  - Summary: In Warsong Gulch and Twin Peaks a bot carrying the enemy flag drops its offensive target, stops attacking
    and chasing, and gets no new target unless the playbook's fight-alone condition holds (exactly one attacker, no
    other enemy within the radius, no fighter of ours near, health 40 percent or more, casual 25). Its run home or its
    hiding spot is unchanged.
  - Why: A carrier kept the target it had before the pickup and chased it for 18 minutes with nobody attacking it, so
    the match ended 0 to 0.
- **The flag strike group walks through midfield fights to the enemy stand** (2026-11-24)
  - Summary: In Warsong Gulch and Twin Peaks, the taker, backup and escort whose plan is to take the enemy flag keep
    moving while in combat until they are within 30 yd of the enemy stand, as long as they are at 40 percent health or
    more (25 percent for casual bots), not rooted or controlled, and held by no more than one melee attacker; they
    still use instant casts on the way. At the stand they fight as before, until the taker has the flag.
  - Why: In a 10 against 10 bot match the strike groups met in the middle, fought there for the whole match and never
    reached a flag (0 to 0 after 25 minutes); the playbook keeps the strike group's fighting at the stand and leaves
    the middle to the mid group.
- **Arathi Basin bots count only the enemies their team can see** (2026-11-24)
  - Summary: The Arathi Basin plan counted enemies at each node from the whole roster. Like the other node maps, an
    enemy now counts only when a living teammate within 70 yd can see or detect it (stealth counts), or a call-out
    placed it there. The check is cached once per plan refresh for every node.
  - Why: Bots reacted to enemies nobody on their team could have seen, which a human team cannot do.
- **Quest retry history survives the quest log** (2026-11-24)
  - Summary: A bot's failure record for a quest is no longer wiped when it accepts the quest again or drops it, only
    when it makes progress or hands the quest in, and quest picks skip a quest that is still backing off. A stalled walk
    to a cross-map transport is reported as such and backed off like a trip stuck on the way.
  - Why: Bots retried the same unreachable quest again and again (the record went back to the first try each time it
    was picked up again), and transport walk stalls were reported as missing routes.
- **A cancelled trade no longer raises liking** (2026-11-24)
  - Summary: After the bot's accept closes a trade, liking is credited only when money or an item really moved (the
    bot's money, its offered items and the other side's items are compared before and after the accept).
  - Why: The core also closes the trade window when it cancels the trade at the last step (a full bag), and such a
    trade was counted as completed.
- **Shared-quest offer limits survive a logout and a restart** (2026-11-24)
  - Summary: The per-human limit (offers per rolling hour across all bots) and the bot and human pair cooldown were
    kept in memory only; the offers now go to a `playerbots_social_quest_offer` table (created at startup like the other
    social tables) and both limits are rebuilt from it when the human is loaded.
  - Why: After a logout or a restart a human could get offers again at once, more often than the documented limits.
- **Review fixes for the new run, sweep and teleport rules** (2026-11-24)
  - Summary: A bot-led run is given up only when every boss left was skipped twice (a retry after the skip ran out also
    failed), not after one failed pull; the leftover-group sweep leaves a member alone while it is in a battleground or
    battlefield raid; a finder bot counts only failed teleport asks in a row (a new time outside starts a new count); a
    dropped-mark timer no longer carries over time from an earlier wait.
  - Why: A code review found that a single failed pull on the last boss rested the dungeon for hours, that the sweep
    could take a bot out of its battleground raid, and that a bot could leave a finder group late in a run.
- **The auction soak bots go to the auction house when they stand in a town** (2026-11-24)
  - Summary: While `AiPlayerbot.Auction.OnlyBots` names bots, a named bot whose auction visit is allowed (cooldown passed, not human-led, no visit under way) that is idle in a town with an auctioneer within 200 yd now switches to its town errands (`BotAuction::SoakVisitDue`, logged as `[AUCTION] ... visit is due, goes there`), and the errand choice sends it to the auctioneer before the idle errands (`ErrandPolicy::Town::auctionDue`, `AuctionVisitPolicy::SoakWantsVisit`, three unit tests). Bots that are not named, and every bot while the list is empty, keep the ordinary odds. Nothing is given to a bot: it sells only what it carries and walks there itself.
  - Why: Seven named bots made two auction house visits in 15 hours. An auction errand needs an idle draw of the town errand status (about 6 percent of the draws), then a third of the idle errands, and the bots are in town only briefly; most of them also stood in saved bot groups that follow a leader far away and run no errands at all (see the stale group entry).
- **A saved bot group with no player and no leader in reach is left** (2026-11-24)
  - Summary: New `BotGroupSweep` (a pass every 30 s on the world thread): in a group of random bots with no player in it that is no finder, battleground or raid group and no party `BotLfm` gathers, a member whose leader has been offline, on another map, or over `AiPlayerbot.StaleGroups.ApartYards` (default 1500) away for `AiPlayerbot.StaleGroups.ApartMinutes` (default 5) leaves the group, logged as `[STALEGROUP]`; `AiPlayerbot.StaleGroups.Enable = 0` turns it off. The same tank that waited on a group mark now drops it (the target icon is cleared) once it has been out of reach and out of sight for five minutes and no player is in the group (`MarkPullPolicy::StaleMark`, `StaleGroupPolicy`, five unit tests).
  - Why: Three bots stayed in one saved group for days: the leader teleported to a random spot (a member may not), the members logged distances of 3000 to 4700 yd for hours, and the tank logged "waits: the mark is out of reach and out of sight" 74 times.
- **A finder bot that cannot get into its dungeon leaves the group after three asks** (2026-11-24)
  - Summary: `LfgTeleportRetryAction` asks for the dungeon teleport at most three times (it was six) at 15 s apart; the next time the trigger fires the bot says so in party chat when a player is in the group, and leaves the group like a finished run (`LfgTeleportPolicy`, four unit tests).
  - Why: A bot whose teleport never works (no valid entrance) asked for the teleport again and again, then sat outside the dungeon as a member that never arrived for the rest of the run.
- **A bot on a ledge above its leader searches further for a way down** (2026-11-24)
  - Summary: In `DungeonUnstuckAction::TryWalkOff`, when the bot has no path at all to its leader and the leader stands more than 10 yd lower, the landing search reads rings out to 30 yd (it was 12), allows a drop up to 30 yd (it was 20), and a landing within 4 yd of the leader's height counts as cheaper than any other (`LedgeWalkOffPolicy::WantsLeaderFloor`, `OnLeaderFloor`, four unit tests). The unseen-only teleport rule is unchanged: the bot still walks off the ledge in view.
  - Why: Two bots stood on a wall walk 40 to 63 yd from their leader, 16 yd above it, for more than five minutes: the 12 yd search found no landing with a path to the leader, and the teleport stays held while a player can see the bot.
- **A bot-led run that cannot reach any boss ends early and its dungeon rests** (2026-11-24)
  - Summary: When the leader of a bot-only run (finder run or hand-formed party) has skipped every boss still to do for lack of progress, and no pack was pulled or fought since the first of those skips, the crawl gives the run up: the bots of a finder run are asked to wrap up as at the time limit, and a hand-formed party is called over like a finished one. The dungeon is then left out of bot-only runs and of bot party recruiting for `AiPlayerbot.LfgBotRuns.FailureCooldownHours` (default 4, 0 for no rest; kept in memory). The rule is `LfgStallPolicy` (six unit tests). The built-in default of `AiPlayerbot.LfgBotRuns.Dungeons` now matches `conf/playerbots.conf.dist` (no 14, no 272).
  - Why: Five of six bot-only runs in a day sat out their 40 minutes without reaching a boss: the tank skipped every boss for no progress, waited for the skips to expire and did it again (eight cycles in Gnomeregan, seven skips of the last boss in the Wicked Grotto), tying up five bots for nothing.
- **Bot-only runs skip Gnomeregan and Maraudon's Wicked Grotto for now** (2026-11-24)
  - Summary: `AiPlayerbot.LfgBotRuns.Dungeons` no longer lists 14 (Gnomeregan) and 272 (Maraudon, Wicked Grotto) by default.
  - Why: Five of six bot-only runs in a day sat out their 40 minutes there without reaching a boss (the tank skipped every
    boss for "no progress"); the cause is still open, and a run that cannot reach a boss only ties up five bots.
- **The finder fills a tank no more than a level under the player** (2026-11-24)
  - Summary: `LfgFill` (`DungeonsFor`) now requires a tank it queues, by native spec, party bot or tank switch, to be at least the requesting player's level minus `AiPlayerbot.LfgFill.TankLevelBelowPlayer` (default 1) and never under the dungeon's minimum level (`LfgFillPolicy::TankLevelFloor`, `TankLevelOk`, three unit tests). Healers and damage dealers keep `LevelWindow`. The rule applies while the player is inside the dungeon's level range, like the window; the highest level of a premade group counts as the player's level.
  - Why: In the Stockade the finder filled a level 21 tank for a level 24 player with mobs at 23 to 24, and one pull chained 14 mobs and wiped (night proof run 2026-11-23).
- **The random password setting is read once** (2026-11-24)
  - Summary: `PlayerbotAIConfig.cpp` read `AiPlayerbot.RandomBotRandomPassword` twice in a row; the second read is gone.
  - Why: Leftover of the release cleanup; harmless, but it reads as a mistake.
- **Bots dive to a target deep in the water** (2026-11-23)
  - Summary: The surface swim lifted every point of a water path, the destination too, so a bot chasing a mob on a lake bed
    swam above it and could not hit it. The last point now keeps the destination's depth when it lies more than 1.5 yd
    under the surface; a destination near the surface (a swimming leader) is lifted as before.
  - Why: A melee bot hung on the surface over a Freshwater Eel it could not reach (Lake Everstill).

## [0.1.0] - 2026-11-23

### Added
- **First public release** (2026-11-23)
  - Summary: The module `mod-aware-bots-548` (player bots for SkyFire 5.4.8, client build 18414), the core patches it
    needs in `patches/`, and the optional AI sidecar `services/aware-ai`.
  - Why: The module ran privately for several weeks; this is its first public snapshot. The development history before
    this point is not published, so the entries of earlier private builds are not listed here.
