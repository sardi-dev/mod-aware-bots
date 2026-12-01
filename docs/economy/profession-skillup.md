# Profession skill-ups for random bots (BT-776)

Measured on the live realm on 2026-12-01 (build 70, 500 random bots online, 548 characters on the RNDBOT accounts),
read-only through the characters database and the 5.4.8 client data. Rules: ADR 0016 and 0017 (nothing is handed out,
skills are earned by gathering and crafting, ranks are bought at trainers).

## 1. What the census shows

Every random bot holds two primary professions chosen by the factory (547 of 548; 1094 slots) and the three
secondary skills it learned at trainers. The chosen pair is heavy on two production professions:

| Profession | Bots | Share of the 1094 slots |
|------------|------|-------------------------|
| Blacksmithing | 344 | 31 % |
| Enchanting | 315 | 29 % |
| Mining | 106 | 10 % |
| Herbalism | 93 | 9 % |
| Skinning | 52 | 5 % |
| Alchemy 38, Leatherworking 36, Inscription 34, Engineering 31, Jewelcrafting 25, Tailoring 20 | 184 | 17 % |

Secondary: First Aid 441, Cooking 457, Fishing 532 (Archaeology 190, Riding 320).

Skill value against the character level (median, 10th to 90th percentile, per 10-level band; `value <= 1` means the skill
was learned and never raised):

| Skill | Bots | Value 1 | At the cap of its rank | Reading |
|-------|------|---------|------------------------|---------|
| Cooking | 457 | 310 (68 %) | 1 | L10-29 median 1; only L40+ bots have risen (median 60, L60+ 272) |
| First Aid | 441 | 259 (59 %) | 1 | the same |
| Blacksmithing | 344 | 262 (76 %) | 0 | L1-29 median 1, L50-59 median 1 (22 of 26 at 1), only L60+ p90 295 |
| Enchanting | 315 | 232 (74 %) | 6 | L1-29 median 1; L30-49 median 135 to 160 (the older bots), L50-59 median 1 |
| Alchemy / Leatherworking | 38 / 36 | 28 / 28 | 0 / 0 | the same |
| Mining | 106 | 13 (12 %) | 3 | gathered: L30-39 median 10, L40-49 48, L50-59 139, L60+ 228 |
| Herbalism | 93 | 7 (8 %) | 6 | gathered: L30-39 median 27, L40-49 102, L50-59 171, L60+ 300 |
| Skinning | 52 | 0 | 9 | looted: L30-39 median 127, L40-49 156, L60+ 331 |
| Tailoring / Engineering / Jewelcrafting | 20 / 31 / 25 | 0 / 0 / 5 | 0 / 2 / 4 | high at every level (old values, see section 2) |
| Fishing | 532 | 217 | 233 | 208 rows with a cap that is not a rank cap (section 2) |

The gathering skills move (Mining, Herbalism, Skinning have the spread a player has: low at the level, higher with
level), so **gathering works**. The production skills do not: three of four Blacksmithing and Enchanting bots, and two
of three Cooking and First Aid bots, sit at value 1 however high their level, because nothing ever makes an item.
The production values above level 30 belong to the old cohort (section 2).

What the bots carry (inventories of the 548): meat 30,385 pieces on 436 bots, cloth 4,931 on 262, metal and stone 9,878 on 147,
herbs 6,634 on 88, enchanting materials 79 pieces on 79 bots. The recipes known: Cooking 428 bots, First Aid 130,
Blacksmithing 347, Enchanting 104 (of the 315).

What a recipe could be made today from the carried reagents (every known recipe, reagents and tools in the bags, skill
below the recipe's grey value and below the rank's cap), computed from `SkillLineAbility.dbc`, `Spell.dbc` and
`SpellReagents.db2`:

| Skill | Bots with at least one recipe makeable | of them, a skill point possible |
|-------|----------------------------------------|---------------------------------|
| Cooking | 113 | 91 |
| First Aid | 51 | 44 |
| Blacksmithing | 22 | 13 |
| Tailoring | 2 | 2 |
| Jewelcrafting | 7 | 2 |
| Leatherworking | 2 | 1 |
| Alchemy, Enchanting, Inscription | 0 | 0 |
| Engineering | 10 | 0 (no point left) |

About 150 bots could raise a skill the moment they craft, and none does: the only crafting code is the alt bots'
gear crafting (`BotCrafting`, `AltBotsCraftGear`). Cooking and Blacksmithing recipes also need a station: 231 of the
240 Cooking recipes need a cooking fire (spell focus 4), 744 of the 809 Blacksmithing recipes an anvil (focus 1),
forged ones a forge (focus 3). First Aid, Tailoring, Leatherworking, Alchemy, Enchanting (item recipes), Jewelcrafting and
Inscription need none.

## 2. BT-197 (free skill increases) and what it left

Two snapshots of every skill row of the RNDBOT accounts, 45 minutes apart (2026-12-01 10:56 and 11:42; saves to the
database lag the server by up to a few minutes in both):

| Skill | Rows | Rows that rose | Points | Largest rise |
|-------|------|----------------|--------|--------------|
| Herbalism | 93 | 4 | 12 | 4 |
| Mining | 106 | 1 | 6 | 6 |
| Skinning | 52 | 1 | 2 | 2 |
| Every other row (First Aid, Cooking, Blacksmithing, Enchanting, Fishing, Riding, Archaeology and the five other production skills) | 2,783 | 0 | 0 | 0 |

No row jumped, no cap changed, no value reached its cap: **the writer is gone**, the 20 points that moved are gathering.
Inventories agree (herbs +48 on 4 bots, metal and stone +41 on 2, leather -3).

What is left is residue of the cheat era, and it is a fixed cohort: the 316 bots with a character guid up to 370 (created
before the fix of 2026-11-16) hold every row that looks unearned. The 232 bots created since (guid above 370, 232 of 232
with Blacksmithing and Enchanting) have value 1 and a rank cap of 75 on every row of those skills, Cooking and
Fishing; First Aid is at 1 on 106 of the 126 that have it, and the other 20 are level 55 to 59 death knights (270, the
class quest reward). In the old cohort Fishing has 315 of 315 rows above 1, 233 at the cap and 208 with a cap that is not a rank cap
(80, 85 ... 330, always 5 times a level); the other skills have 17 such rows (Engineering 1, Enchanting 3, Skinning 3,
Jewelcrafting 4, Inscription 3, Archaeology 3) and Tailoring, Engineering and Jewelcrafting values are high at every
level. The earlier measure "fishing at value = cap on 287 of 329 bots" is this same cohort; nothing new joins it.

Fishing does not move because a random bot has no fishing action (`go fishing` belongs to the master's fishing strategy).

## 2b. A second leak: every new bot is a Blacksmith and an Enchanter (BT-778)

All 232 bots created since the fix hold exactly Blacksmithing and Enchanting, 0 of them any other pair, although the
factory's pair tables never give that pair (`GetClassProfessionPairs`, `GetRandomProfessionPairs`: Blacksmithing goes with
Mining, Enchanting with Tailoring). The old cohort has 15 different pairs. All 232 also know spells 2018 and 7411
(Apprentice Blacksmithing and Enchanting).

The cause: the free trainer sweep (`InitAvailableSpells`, at randomization and on level-up) skips trainers whose cached type
is "trade skill" (`TrainerSpellData::trainerType`), and the core sets that type only for a trainer that teaches a spell
with a learn-spell effect of a profession (`ObjectMgr::AddSpellToTrainer`). Lien Farner (creature 47384, "Profession
Trainer", Goldshire) lists the apprentice spells of all eleven professions directly (skill-step effects 47 and 118), so
he is cached as a plain trainer, passes `IsTrainerSpellAllowedForBot`, and the sweep teaches every random bot the first
two apprentice spells it reaches (2018, 7411) until the two primary slots are full. Cooking and First Aid apprentices
are on other trainers and are learned the earned way (142 and 106 of the 232).

Consequence: the population grows only in Blacksmiths and Enchanters who cannot gather, so the gatherers (86 of the 316
old bots hold Mining, Herbalism or Skinning) are not replaced as old bots log out of the world's economy, and there will
be no supply for any crafting. With `AiPlayerbot.RandomBotsEarnFirstRanks = 1` (default 0) the sweep teaches a random bot no
trade skill spell whatever trainer lists it, and a bot pays at the unclassed profession trainers like at any other
(`SweepMayTeach`, `ProfessionTrainerFor` in `BotProfessionProgress.h`, tests). It leaves the 232 bots as they are; their
two rows are at value 1 and could be removed at a restart so they pick their stored pair at a trainer (section 4).
Open question for the owner: the data has only one trainer for the apprentice ranks (Alliance, Goldshire) and four
Blacksmithing trainers in the whole world, so with the switch on most new bots will go without a profession for a long time.

## 3. The gap and the fix

The biggest gap against our own scorecard (and against the reference, whose factory sets skills for free and whose
crafting is by command) is that production and secondary skills never rise for 1,000 profession slots while gathering
works. The fix stays inside the earned-world rules:

* A random bot in town runs a **crafting visit** (`ErrandPolicy::Errand::Craft`, an errand of the existing town errand
  system) when a recipe it knows still gives a skill point and it carries the reagents. Needs (repair, vendor, trainer, mail)
  and a due auction visit come first; the visit comes before idle errands.
* The visit goes to the station the recipe needs (a cooking fire, an anvil, a forge: a real object of the world with the
  right spell focus, the core's own check, standing within 40 yards of a vendor, innkeeper, banker, auctioneer, repairer
  or trainer so a camp fire in the field never counts) or, for a recipe that needs none, to the inn (else a mailbox or
  the bank). The kinds of recipe are tried best first (`SkillCraftPolicy::OrderedFoci`): a town without an anvil still
  offers the inn for the bandages a smith can make.
* At the spot the bot casts the recipe the core would let it cast (`CanCastSpell`: skill, station, tools, reagents,
  cooldown), as long as it still gives a point: orange before yellow before green, fewer reagents first, the lagging skill
  first (`SkillCraftPolicy::Choose`). The core takes the reagents and gives the skill point (`Player::UpdateCraftSkill`).
* A visit lasts at most 30 casts and 150 seconds, ends after 10 seconds without a cast or 3 failed casts, and the next
  visit comes 8 to 15 minutes later (30 minutes after a visit that made nothing, 3 minutes after one that never arrived).
* Only plain item recipes are crafted: a trade spell that creates an item from reagents, no enchant of a target, no
  cooldown over a minute. Mining's smelting counts (it raises Mining and feeds Blacksmithing).
* Nothing is bought, handed out or created: the reagents are the bot's own; the sale trip keeps them (First Aid bots
  now keep cloth like tailors: `PROFESSION_FIRST_AID` in `BotSalePolicy.h`).

Cost at 500 bots: the recipe index is built once; a bot looks at its spell book (a few hundred spells) when it plans an
errand (once a minute at most, cached) and while it stands at its spot (once per 1.5 s); no scan of all recipes per tick.

## 4. Not done, in order of size

1. **Supply.** Blacksmithing and Enchanting bots (51 % of the slots) have no reagents: ore and bars come from the
   miners, enchanting dust from disenchanting. Of the 51 reagents of the starter recipes of the ten production skills only
   14 are sold by vendors (thread, flux, vials, spices, blasting powder, Strange Dust at 8 silver); the rest are drops and
   gathers. The earned way is the auction house (crafters buy the materials the gatherers list, ADR 0033 buy rules).
   Size L, outside this lane's switch.
2. **Disenchanting** for the 315 Enchanting bots (unwanted green and better gear into dust) and **Enchant item** recipes
   (needs a target item): size M each.
3. **Fishing** at a pool or shore for the 532 Fishing bots (no random bot fishes): size M.
4. **Reset of the cheat-era residue** (section 2) and **of the 232 free Blacksmith-Enchanters** (section 2b): SQL the lead may run
   at a restart after the owner's yes, below.
5. **Rank training for production bots** works only if the bot has the skill value the next rank asks (Journeyman asks
   50), which crafting now makes possible.

The reset SQL (not run; characters must be offline, so the lead runs it at a restart). Fishing rows of the old cohort back
to a first rank, and the two free apprentice rows of the new cohort removed with their spells and recipes so the bot
walks to a trainer for its stored pair:

```sql
-- 1. old cohort: a Fishing cap that is not a rank cap goes back to the first rank
UPDATE characters.character_skills cs
JOIN characters.characters c ON c.guid = cs.guid
JOIN auth.account a ON a.id = c.account
SET cs.value = LEAST(cs.value, 75), cs.max = 75
WHERE a.username LIKE 'RNDBOT%' AND cs.skill = 356 AND cs.max NOT IN (75, 150, 225, 300, 375, 450, 525, 600) AND cs.value > 75;

-- 2. new cohort (guid above 370): Blacksmithing and Enchanting at value 1, never raised
DELETE cs FROM characters.character_skills cs
JOIN characters.characters c ON c.guid = cs.guid
JOIN auth.account a ON a.id = c.account
WHERE a.username LIKE 'RNDBOT%' AND c.guid > 370 AND cs.skill IN (164, 333) AND cs.value <= 1;
-- and the two apprentice spells, or the trainer sees them as known; the recipes the sweep added stay (a recipe of a skill the
-- bot lacks cannot be cast, and BotCrafting skips it)
DELETE sp FROM characters.character_spell sp
JOIN characters.characters c ON c.guid = sp.guid
JOIN auth.account a ON a.id = c.account
WHERE a.username LIKE 'RNDBOT%' AND c.guid > 370 AND sp.spell IN (2018, 7411);
```

## 5. How to measure after a deploy

1. Turn on `AiPlayerbot.RandomBotsCraftForSkill = 1` (needs a restart: the strategy is added when a bot's engines are built).
2. Read `[CRAFT]` lines: `grep "\[CRAFT\]" logs/world/Server.log` (one line per finished visit: bot, skill, value
   before and after, casts, failed casts, last recipe, seconds). Expect 5 to 20 per minute at 500 bots once the first
   hour has passed, a few casts each, with `value` rising for the lagging skills.
3. Census SQL (read only), twice 60 minutes apart: the `value <= 1` count for skills 185, 129, 164, 333 (target: it falls),
   and no `value = cap` jump bigger than crafting can give (a recipe gives 1 point per cast, so at most 30 per visit).
4. Station arrivals: an empty visit writes no `[CRAFT]` line; count the errands with `[ERRAND]` debug on a named bot
   (`AiPlayerbot.DebugBots`), target type "craft".
5. Cost: tick times in `[PMON]` unchanged (the visit adds nothing to bots that are not in town).

## 6. The first-rank errand and the trainers (BT-778, `AiPlayerbot.RandomBotsEarnFirstRanks = 1`)

Regular profession trainers teach the apprentice rank through the learn spells of shared lists: an `npc_trainer` row with a
negative spell points at the list `entry = -spell`, and the core merges the list into the trainer when it loads
(`ObjectMgr::LoadTrainerSpell`), so `GetNpcTrainerSpells` already returns it. Saru Steelfury (3355, Orgrimmar) has
`-200401`, and list 200401 starts with 2020 (reqskill 164, cost 10, reqlevel 5), the learn spell that teaches Blacksmithing.
Both factions have trainers; the errand is what was missing.

How a random bot learns its stored pair (`ProfessionTrainerPolicy.h`, `BotTraining::FirstRankWanted`, `NewRpgWanderNpcAction`):

1. **Wanted.** The first skill of the stored pair (`firstSkill`, `secondSkill`) that the bot does not have, while a primary
   slot is free and it has 10 copper of free money (the reserve rules of `BudgetValues` apply). Kept per bot for a minute.
2. **Errand.** `ErrandPolicy::Errand::Profession`, after the class trainer and before mail and idling. In a town the bot picks
   the nearest trainer within 200 yards whose list teaches it that first rank now (`GetTrainerSpellState` green, the stored pair
   allows it, level and slot). It stays 20 to 40 seconds and the existing training trigger buys the rank
   (`[PROFESSION] ... learns skill=...` at INFO).
3. **Far trainer.** With none in reach, it walks to the nearest friendly trainer on its own map within 1500 yards that teaches
   that profession at its level (index of the trainer spawns built once from the world data, no per-tick scan), and the town
   errand takes over 120 yards from it. The walk ends after 5 minutes, on a map change, or when the wandering status
   ends (5 minutes); the next try, 6 minutes after the last, starts from where the bot stands, so a long way is walked in legs.
   A trainer on another map is not walked to (no cross-map trip yet): that bot learns when its roaming brings it to a
   town with a trainer.
4. **Rank training** is the existing one (`BotTraining`, `AiPlayerbot.RandomBotsVisitTrainers`).

Trainers by faction, read from the world data (`npc_trainer` with the references resolved, creature spawns with the nearest
`game_tele` name). A profession is served when the trainer's list has its apprentice learn spell or skill-step spell:

| Faction | Town | Trainers (entry) | Covers |
|---------|------|------------------|--------|
| Alliance | Goldshire (Elwynn) | Lien Farner (47384, template type 0, apprentice spells directly), Smith Argus, Adele Fielder, Helene Peltskinner | all 11 |
| Alliance | Dolanaar (Teldrassil) | Iranis Shadebloom (47420), Cyndra Kindwhisper, Malorne Bladeleaf | all 11 |
| Alliance | Honor Hold (Hellfire) | one trainer per profession (16823, 18771-18777, 18779, 18802, 30721) | all 11 |
| Alliance | Valgarde, Valiance Keep (Northrend) | one trainer per profession | all 11 |
| Alliance | Craftsmen's Terrace (Darnassus) | Me'lynn, Ainethil, Telonis, Taladan, Eladriel, Feyden Darkin, Aessa Silverdew | 7 (no Blacksmithing, Herbalism, Mining, Engineering) |
| Alliance | The Great Forge (Ironforge) | Bengus Deepforge, Geofram Bouldertoe, Fimble Finespindle, Reyna Stonebranch, Jormund Stonebrow, Gimble Thistlefuzz, Balthus Stoneflayer, Elise Brightletter | 8 (no Alchemy, Engineering, Jewelcrafting) |
| Alliance | Stormwind | Dwarven District, Mage Quarter, Old Town trainers (Therum Deepforge 5511, Simon Tanner 5564, Lilliam Sparkspindle 5518 and others) | spread over its quarters |
| Horde | Brill (Tirisfal) | Nedric Sallow (47400), Faruza, Carolai Anise, Vance Undergloom | all 11 |
| Horde | Razor Hill (Durotar) | Runda (47418), Dwukk, Krunn, Mukdrak | all 11 |
| Horde | Bloodhoof Village (Mulgore) | Lalum Darkmane (47419), Chaw Stronghide, Yonn Deepcut | all 11 |
| Horde | Vengeance Landing (Northrend) | one trainer per profession | all 11 |
| Horde | The Drag (Orgrimmar) | Godan, Yelmak, Magar, Karolek, Thuwd, Roxxik, Muraga | 7 (no Blacksmithing, Mining, Jewelcrafting, Inscription; those are elsewhere in the city: Grommash Hold has Opuno Ironhorn 44781, Rento 44782, Hiwahi 44783, Jandi 3404, and Saru Steelfury 3355 stands at 2086, -4837) |
| Horde | Thunder Bluff | Karn Stonehoof, Brek Stonehoof, Tepa, Una, Teg Dawnstrider, Komin Winterhoof, Mooranta, Engineer Palehoof, Nahari Cloudchaser | 9 (no Alchemy, Inscription) |
| Horde | Thrallmar (Hellfire) | seven trainers | 7 |
| Neutral | Shattrath: Aldor Rise, Scryers' Tier | one trainer per profession | all 11 |
| Neutral | Dalaran | one trainer per profession | all 11 |
| Neutral | Wandering Isle (map 860) | Whittler Dewei (57620, all 11), Elder Oakpaw (65043, 9) | Pandaren start |
| Neutral | Jade Forest, Vale (map 870) | Len the Hammer, Lai the Spellpaw, Ni Gentlepaw, Mai the Jade Shaper, Inkmaster Wei and others | per profession |

The three Horde and two Alliance "Profession Trainer" entries in the starting towns (47400, 47418, 47419, 47420, 47384) teach
all eleven primary professions from one NPC, so a starting bot of either faction finds its pair in or next to its first
town. Silvermoon (Court of the Sun, Royal Exchange), the Undercity (Magic, Rogues and Trade Quarters, Canals) and the Exodar
(Crystal Hall) have their trainers in the quarters of the data, one per profession. How it was read: the core's own merge of
`npc_trainer` (rows with a negative spell resolved to the list `entry = -spell`), the learn or skill-step spells whose
effect is a primary profession skill (`SpellEffect.dbc`: effect 36 learning an effect 118 spell, or effect 118 itself),
creature spawns of those entries in open-world maps (phase 0), the faction template's `ourMask`, and the nearest
`game_tele` name within 250 yards.

Re-measure when the switch goes on: `grep "\[PROFESSION\]" logs/world/Server.log` (goes to, walks to, no trainer, learns);
census: bots with fewer than two primary skill rows should fall, and the new cohort's pairs should match their stored
pair instead of 232 of 232 Blacksmithing and Enchanting (the existing rows need the reset in section 4).

## 7. Dust for the Enchanting bots (BT-780, `AiPlayerbot.RandomBotsDisenchant`) and the gathering summary (BT-779)

About the spells a profession grants (Disenchant at Enchanting 1, the First Aid bandages, the smelting spells): a census of
`character_spell` finds none of them on any character, real players included (0 of 322 Enchanting bots with spell 13262; 311 of 441
First Aid bots without their first bandage recipe). That count was a false alarm, see section 8: the core stores these spells as
dependent spells, which `Player::_SaveSpells` never writes, and learns them again at every login.

What a bot disenchants (`DisenchantPolicy.h`, `BotDisenchant.cpp`): a bag item that `BotSale::SelectItemsToSell` lists (so
nothing the vendor trip protects: equipped, upgrades, quest items, tools, materials, food), a weapon or armor of quality
uncommon to epic with a disenchant table, soulbound or uncommon (a tradable rare or epic stays for the vendor trip and the
auction), and only when the bot's Enchanting skill reaches what the item's level asks: the item data carries it, filled from
`ItemDisenchantLoot.dbc` by item class, quality and item level (`ObjectMgr::FillDisenchantFields`), and the spell's own
check refuses a low skill (`SPELL_FAILED_LOW_CASTLEVEL`). There is no skill-up in Disenchant. The easier item goes first.
A bot looks at its bags every 90 seconds at most, casts standing still outside instances and groups, at most 8 items in a
run and a run every 5 minutes. The open loot is stored as a gathered node's loot is, and the item goes with the loot release.

The `[GATHER] summary` line (BT-779): `window=3600s nodes=N bots=B points=P herbalism=nodes/bots/points mining=... fishing=...
skinning=...`, once an hour; the bots' skill rows no longer need two snapshots to show gathering.

Re-measure: `grep "\[GATHER\] summary" logs/world/Server.log` (the first line comes an hour after the start);
`grep "\[DISENCHANT\]"` for the run ends; census: Enchanting bots that know spell 13262, and the `character_inventory` count of
trade goods of subclass 12 (dust, essence, shard) on Enchanting bots.

## 8. The granted spells are not in the database, by design (BT-810)

**Finding.** `Player::learnSkillRewardedSpells` teaches the spells a profession grants with its skill value (SkillLineAbility rows
with acquire method 1: `ABILITY_LEARNED_ON_GET_PROFESSION_SKILL`, each with the skill value it asks). The core calls it when a
skill row is added (`Player::SetSkill`), when a skill row is loaded at login (`Player::_LoadSkills`) and when a skill value passes
a rank start (`Player::UpdateSkillPro`: 75, 150, 225 ... 600). It learns them with `dependent = true`, and `Player::_SaveSpells`
writes only spells that are not dependent, so **they never reach `character_spell`**. The check against the table cannot see them:

| Where | Granted spells found in `character_spell` |
|-------|-------------------------------------------|
| 548 random bots, every profession and secondary skill | 0 |
| Real accounts (SARDI, PROBE2, BOTTEST ...) with the same skills | 0 |
| Spells learned at a trainer (apprentice ranks, Heavy Linen Bandage, ...) | present (132 bots know Heavy Linen Bandage) |

There is no factory, sweep or reset path that loses them: `BotFactory::InitTradeSkills` sets no skill value, the trainer sweep
learns apprentice spells through `addSpell`, which adds the skill row and calls the rewarded-spells function, and the reset SQL
touches only rows. Disenchant (13262) and the 4 Enchanting spells, the first bandage of First Aid and the Cooking starter recipes are in the spellbook of an online bot from the login on. BT-780's first reading ("no Enchanting bot knows
Disenchant") was this artefact.

**The real gap.** `UpdateSkillPro` asks only at the rank starts, but the data grants at other values: First Aid at 40, 80, 115,
180 and 210 (the heavier bandages), Blacksmithing and Tailoring at 500 and 550, Leatherworking at 500 and
575 (the other skills grant at 1 or at rank starts only). A bot that raises First Aid past 40 while it stays online does not learn
Heavy Linen Bandage until its next login, so crafting for skill (BT-776) would stall at the grey value of Linen Bandage (60) for a
bot that stays online for days. 178 of 444 First Aid bots are at 40 or more, 100 at 80, 62 at 210.

**Fix.** `BotSkillGrants::Ensure(bot, skill)` (`SkillGrantPolicy.h`: the thresholds come from the client data once) asks the core
again when a random bot's value has passed a threshold it was not asked about, and for the first time per bot and skill. It runs where
a skill can have risen: after every node a bot gathers (`GatherLog::Count`), and when a crafting visit is planned and at each pick
(`BotCrafting`), and before a disenchant look (`BotDisenchant`). It is one hash lookup and a walk over at most 9 values when nothing
changed. When an ask teaches something it writes `[SKILLSPELLS] <bot> skill=<id> value=<n> learned=<k>`; that is the live count of
bots that were missing a granted spell.

**Census, before and after.** The database cannot be used (above). Live: `grep "\[SKILLSPELLS\]" logs/world/Server.log | awk '{print $5}' | sort | uniq -c`
counts the lines per skill: expect none for Enchanting, Cooking, Fishing, the gathering skills (their spells come at login), and
lines for First Aid when a bot passes 40, 80, 115, 180 or 210 online. The bots at risk before the fix, by value (read only):

```sql
SELECT SUM(k.value>=40) ge40, SUM(k.value>=80) ge80, SUM(k.value>=115) ge115, SUM(k.value>=180) ge180, SUM(k.value>=210) ge210, COUNT(*) bots
FROM characters.character_skills k JOIN characters.characters c ON c.guid=k.guid JOIN auth.account a ON a.id=c.account
WHERE a.username LIKE 'RNDBOT%' AND k.skill=129;
```

(2026-12-01: 178, 100, 80, 64, 62 of 444.)

## 9. Why the errands ran so rarely on build 71, and the fix (BT-811)

Build 71, 60 minutes with 500 bots: 11 `[CRAFT]` lines from 10 bots, 2 `[PROFESSION]` lines (one bot, "no trainer on map 1 within
reach"), no purchase, while 233 bots lack a primary profession. What the code and the log say:

1. **Bots act 10 percent of the time.** `AiPlayerbot.BotActiveAlone = 10` with a rotation slot of 30 seconds
   (`BotActiveAloneDurationSeconds`): away from a player a bot ticks in 1 slot of 10, so every walk of the town errands takes ten
   times its length (`PlayerbotAI::AllowActive`, `GetFixedBotNumber`). A 5 minute walk is 50 minutes.
2. **The errands run only in the wandering status.** `NewRpgWanderNpcAction` is drawn with weight 10 against 70 for quests, 25
   for grinding and 10 for gathering (about 7 percent of the draws), and only with 3 or more NPCs around
   (`CheckRpgStatusAvailable`). A bot's status draws come once a status ends (a quest or a grind lasts minutes of its own active time), so a
   draw of the wandering status is rare per bot and hour (an estimate: the log has no counter of status draws). One bot in 233
   reached the profession block in 75 minutes.
3. **The profession walk was too short.** `FAR_TRAINER_YARDS` was 1500: a bot in the Barrens or Stonetalon finds the nearest
   Mining trainer further away and logs "no trainer within reach" (Vellach, level 24, skill 186, map 1). It then retried every
   6 minutes, and the status ended after 5 minutes whatever the walk.
4. **The first rank waited for the reserve.** `FirstRankWanted` and `LearnAffordable` used "free money for spells", the money
   above the reserves of repairs, gear and travel. The cohort has 40 silver or more (level 0 to 29: 4,000 to 30,000 copper
   on average), so the reserve was not the blocker here, but a poorer bot would never have bought 10 copper of training.
5. **Crafting needs a town.** A crafting visit is chosen in a town only (a station near town folk, or the inn), but the wandering
   status is drawn wherever the bot stands, mostly in quest zones.

What changed:

| Gate | Before | After |
|------|--------|-------|
| Draw weight of the wandering status for a bot with a profession to learn | 10 | 60 |
| Same for a bot with a recipe to craft (NPCs around) | 10 | 30 |
| Wandering status with fewer than 3 NPCs around | not drawn | drawn for a bot with a profession to learn (the walk needs no NPCs) |
| Reach of the walk to a trainer | 1500 yd, 5 min | 4500 yd, 15 min (status 15 min) |
| A bot on such a walk | ticks 1 slot in 10 | ticks every slot (like a bot on a roam trip's transport leg) |
| Next try after "no trainer on this map" | 6 min | 30 min |
| First rank money | free money above the reserves | the bot's own money (10 copper) |
| Crafting visit with no station or corner in reach | skipped | walk to the nearest innkeeper on the map (4500 yd), one walk per 20 minutes, the crafting errand is chosen there |

Expected rates (estimates from the draw weights, the 10 percent activity and the cohort, not measured): the profession draw
share rises from about 7 percent to about 30 percent of the draws and the walk no longer stalls, so of the 233 bots about
60 to 100 reach a trainer or start a far walk in the first hour, and the purchases follow within the hour for those on a map
with a trainer at their level (all 11 professions have trainers on Eastern Kingdoms, Kalimdor and Outland for both factions,
section 6); the cohort should be done within about 4 hours. Crafting visits: about 3 times the draws, so about 30 per hour with
the same 150 bots with reagents, and fewer once those have used them.

How to check on the next build: `[PROFESSION]` lines (goes to, walks to, no trainer, learns) and `[CRAFT]` lines (walks to
town, visit ends); the census of bots with fewer than two primary rows (`craft_check.sh`). A probe for the lead: `.botprobe
Vellach on` (level 24, wants Mining, map 1) and watch for `[PROFESSION] Vellach ... walks to trainer` within a few minutes of
its next wandering draw, then the `learns` line when it arrives; for a bot without a stored pair the first line never comes
(the pair is in the closed `playerbots` table, which the read-only user cannot read, so it was not inspected).
