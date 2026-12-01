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
Bots below level 30 hold no fire-or-anvil recipe materials that they use, and above 30 the older bots' values come from the
free skills of the cheat era (section 2).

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

## 2. BT-197 (free skill increases)

Snapshot 1 (2026-12-01 10:56) and snapshot 2 are in section 5. The shape of the data tells the story:

* All 15 profession skills except Fishing have a rank cap on every row (75, 150, 225, 300, 375): 0 non-standard caps for
  First Aid, Cooking, Blacksmithing, Leatherworking, Alchemy, Herbalism, Mining and Tailoring.
* Fishing has 208 rows with a cap that is 5 times a level (80, 85 ... 330) and `value = cap`; the other professions have
  17 such rows in total (Engineering 1, Enchanting 3, Skinning 3, Jewelcrafting 4, Inscription 3, Archaeology 3).
  Those are the rows the old free-skill writer left before the fix of 2026-11-16 (`SetRandomSkill` raised the cap to
  5 times the level at every level-up and the skill-ups ran into it). They do not move: Fishing needs a fishing action,
  and a random bot has none (the `go fishing` action belongs to the master's fishing strategy).

So the writer is gone and the residue stays until the lead resets it (section 4).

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
4. **Reset of the BT-197 residue** (section 2): a SQL the lead may run after the owner's yes, below.
5. **Rank training for production bots** works only if the bot has the skill value the next rank asks (Journeyman asks
   50), which crafting now makes possible.

The reset SQL (not run; a bot's Fishing row with a cap that is not a rank cap and a value above 75 goes back to a
first-rank value; characters must be offline, so the lead runs it at a restart):

```sql
UPDATE characters.character_skills cs
JOIN characters.characters c ON c.guid = cs.guid
JOIN auth.account a ON a.id = c.account
SET cs.value = LEAST(cs.value, 75), cs.max = 75
WHERE a.username LIKE 'RNDBOT%' AND cs.skill = 356 AND cs.max NOT IN (75, 150, 225, 300, 375, 450, 525, 600) AND cs.value > 75;
```

## 5. How to measure after a deploy

1. Turn on `AiPlayerbot.RandomBotsCraftForSkill = 1` (needs a restart: the strategy is added when a bot's engines are built).
2. Read `[CRAFT]` lines: `grep "\[CRAFT\]" logs/world/Server.log` (one line per finished visit: bot, skill, value
   before and after, casts, failed casts, last recipe, seconds). Expect 5 to 20 per minute at 500 bots once the first
   hour has passed, a few casts each, with `value` rising for the lagging skills.
3. Census SQL (read only), twice 60 minutes apart: the `value <= 1` count for skills 185, 129, 164, 333 (target: it falls),
   and no `value = cap` jump bigger than crafting can give (a recipe gives 1 point per cast, so at most 30 per visit).
4. Station arrivals: `[CRAFT]` lines whose `casts` is 0 do not exist (an empty visit writes nothing); count the errands with
   `[ERRAND]` debug on a named bot (`AiPlayerbot.DebugBots`), target type "craft".
5. Cost: tick times in `[PMON]` unchanged (the visit adds nothing to bots that are not in town).
