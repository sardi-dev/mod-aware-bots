# Role sheet: healer (all six healing specialisations)

- **Status:** draft of 2026-11-12, mana plan section 9 added 2026-11-30, written with the first implementation (BT-157, compile pending, not tested live, not
  merged). Facts about the code were checked by reading the call sites at `main` (commit b518acb) unless a line says
  "inference". Levels and costs are from the class sheets (`docs/class-sheets/`), which carry the 5.4.8 data.
- **Owner direction (2026-11-12):** bot healers are too passive: "they do a little of actions only, sometimes just
  standing on the same place until somebody takes damage". A priest keeps shields on the tank at least, with mana
  guardrails; healers in general are proactive. Guardrails: shield and a heal over time on the tank before and during
  every pull while mana is above 30 percent; on other members only above 60 percent mana or when they take damage;
  below 30 percent only reactive heals, and the healer asks to drink; stay near the group with sight on the tank. Same
  day: a priest raised a bot but never a player, who lay dead a minute and ran back.
- **Skill tiers (design decision 0017, 20 percent expert, 60 good, 20 casual since 2026-12-06):** every rule below is marked **core** (all tiers),
  **good** (good and expert) or **expert**.
- **Scope:** five-player dungeons first, raids brief at the end.

## 1. What a good healer does

### Between pulls
- Stays where it has sight of the tank and is inside its heal range of him (core). Never sits far behind a wall.
- Drinks below 70 percent mana in a five-player dungeon (core, `DungeonHealerDrinkMana`), asks the group to wait in chat (existing
  `DungeonChat` DRINK line). A tank bot waits for each healer to reach the configured 70 percent by default for trash,
  and 70 percent for bosses (`MarkTriggers.cpp` `WaitReason`).
- Tops up anyone below 85 percent with the cheap heal over time, then drinks (class sheets, core).
- Raises dead members, real players first (section 5, core).

### At the pull
- The tank is about to pull when the leader's mark, or the tank's own target, is a living hostile that is not fighting,
  within 40 yards of the tank. The healer prepares him before the mob arrives:
  1. first spell (**core**): Power Word: Shield (disc), Renew (holy), Riptide (restoration shaman), Rejuvenation
     (druid), Renewing Mist (monk), Beacon of Light (paladin);
  2. second spell (**good**): Renew (disc), Earth Shield, Lifebloom, Sacred Shield (if talented);
  3. third (**expert**): Prayer of Mending (priest, 68), Enveloping Mist (monk, 3 Chi).
- Needs more than 30 percent mana. The preparation of one pull target lasts 20 seconds at most (a group that drinks
  must not make the healer renew every 15 seconds). A bot tank's mark counts only when the whole group is ready; a
  human tank's selected target counts at once.

### In the fight
- Triage (unchanged, class sheets): critical member first, then the tank, then the rest, lowest first.
- Tank upkeep continues while mana is above 30 percent (core): the shield whenever Weakened Soul is gone, the heal over
  time whenever it is missing, Lifebloom to three stacks, Earth Shield and Beacon kept up.
- Members other than the tank:
  - above 60 percent mana: a heal over time on the heal target when he is below 98 percent (**good**);
  - 30 to 60 percent: only on a member whose health fell in the last 6 seconds (**expert**);
  - 30 percent or below: nothing proactive. Reactive heal chains run as before; the shared save-mana rule still holds
    back inefficient top-ups below 60 percent.
- At 30 percent or below, after 15 seconds of combat, the healer says it is low on mana (existing LOW_MANA line, was
  25 percent). Mana cooldowns (Shadowfiend, Mana Tea, Innervate, Mana Tide, Divine Plea) stay as in the class sheets.
- Walks back to the tank when it lost sight of him or stands beyond its heal range (**core**), by path, around corners.
- Steps into sight of a hurt member she cannot heal (BT-883): the tank first, then the member with the least health, when he
  has been out of her sight or beyond her heal range for 3 seconds and is hurt under the tier's line - **core** under 60
  percent (tank under 75), **good** under 75 (tank 90), **expert** under 90 (tank at any loss). She walks by path to the
  nearest spot on a ring round him within heal reach (never past 40 yd) that sees him and, if one does, the tank too,
  outside the hazards the dungeon marks (**core**; out of a fight only a member who is fighting and out of her sight counts, the rest is the follow walk; the hazard source is `DungeonHazards`, Temple of the Jade Serpent
  first). She does not walk while she sits to drink (the owner's 50 percent drink rule stands), has no mana to cast
  (5 percent or less), or has a spell channelled.

### After the fight
- Top up with heals over time, raise the dead, drink, then the next pull.

## 2. Spells that fill each job (level, source: class sheets)

| Job | Disc priest | Holy priest | Resto shaman | Resto druid | Mistweaver monk | Holy paladin |
|-----|-------------|-------------|--------------|-------------|-----------------|--------------|
| Pre-pull 1 (core) | Power Word: Shield (5) | Renew (26) | Riptide (10) | Rejuvenation (4) | Renewing Mist (42) | Beacon of Light (39) |
| Pre-pull 2 (good) | Renew (26) | Prayer of Mending (68, expert) | Earth Shield (26) | Lifebloom (36) | Enveloping Mist (16, 3 Chi, expert) | Sacred Shield (talent) |
| Proactive top-up | Renew | Renew | Riptide | Rejuvenation | Renewing Mist | Holy Shock (10, 8 percent mana, no heal over time exists) |
| Ask to drink | chat, shared | chat, shared | chat, shared | chat, shared | chat, shared | chat, shared |

Monk note: Enveloping Mist costs 3 Chi and no mana; before level 42 the mistweaver has no heal over time and no Chi source
the bot uses, so the pre-pull line is silent there (class sheet BT-135).

## 3. Thresholds and where they live

| Rule | Value | Where |
|------|-------|-------|
| Tank upkeep needs mana above | 30 percent | `Utils/HealerGuardrails.h` `REACTIVE_ONLY_MANA_PCT`, gate `HealerUpkeep::TankUpkeepAllowed` |
| Top-up of any hurt member above | 60 percent | `PROACTIVE_MEMBER_MANA_PCT` |
| Recent damage window | 6 s | `RECENT_DAMAGE_WINDOW_MS` |
| Member counts as hurt below | 98 percent | `PROACTIVE_HEALTH_CEILING_PCT` |
| Pre-pull window per target | 20 s | `PRE_PULL_WINDOW_MS` |
| Pull target within | 40 yd of the tank | `PRE_PULL_TARGET_RANGE` |
| Walk back to the tank beyond | heal distance 25 yd, or no sight | `HealerTankToReachValue`, `AiPlayerbot.HealDistance` |
| Step into sight of a hurt member: health under, by tier | member 60 / 75 / 90 percent, tank 75 / 90 / 100 | `Utils/HealerSightPolicy.h` `ThresholdPct` |
| Step into sight: unseen or out of range for | 3 s | `UNSEEN_MS`, value `HealerSightMemberValue` |
| Step into sight: spots | 3 rings of 12 round the member at 40, 70 and 95 percent of the heal reach (25 yd default, cap 40), floor within 8 yd, 4 path searches, path at most 3 times the straight line plus 20 yd and 90 yd | `RING_SHARES`, `SPOT_MAX_DZ`, `PATH_SEARCHES`, `PathAcceptable` |
| Step into sight: search gap, walk hold, give-up, log gap, steps per member | 4 s, 8 s, 20 s, 10 s, 5 | `SEARCH_GAP_MS`, `WALK_HOLD_MS`, `GIVE_UP_MS`, `LOG_GAP_MS`, `MAX_STEPS_PER_MEMBER` |
| Rejoin walk: no member within, then for | 40 yd, 30 s (beyond sight distance, or still 20 s) | `Utils/GroupRejoinPolicy.h`, `StuckMemberPolicy.h` |
| Rejoin drop of a stale combat flag | two 10 s windows in which the bot moved under 5 yd and gained under 5 yd on the tank, no damage (core hook) for 30 s, no attacker within 6 yd, no player or player pet attacking; then `CombatStop` plus `deleteReferences` | `GroupRejoinPolicy.h` `NextStep`, `FlagIsStale` |
| In-combat "low on mana" line at or below | 30 percent | `DungeonChat.cpp` `WatchMana` via `ShouldAskToDrink` |
| Skip a member another group member is already healing, from | the critical threshold (20 percent) up | `Utils/HealOverlapPolicy.h`, used in `PartyMemberToHealValue.cpp` (2026-11-30: two healers both cast Flash of Light on one member; was 65 percent) |
| Cheapest covering heal in a fight below | 40 percent mana, for a member at or above the critical threshold | `Utils/HealChoicePolicy.h` `CHEAP_HEAL_MANA_PCT`, glue `HealPartyMemberAction::Execute` (BT-730) |
| A heal covers a deficit when it restores at least | 60 percent of the missing health | `COVER_SHARE_PCT` |
| With mana to spare a heal is wasteful above | twice the missing health, when a cheaper one covers | `WASTE_SHARE_PCT` |
| Out-of-combat Flash of Light top-up of a non-Holy paladin | with a healer in reach only under the critical threshold, with none under the medium threshold (65) | `TankOffhealPolicy::MayHeal`, trigger `paladin top up` (BT-731) |
| Dungeon drink starts below, and the tank's trash ready test needs | 70 percent mana by default; the boss ready test remains 70 | `AiPlayerbot.DungeonHealerDrinkMana` (`GenericTriggers.cpp` `DungeonDrinkTrigger`), `Utils/MarkPullPolicy.h` `BOSS_HEALER_MANA_PERCENT` |

## 4. What the bots do today (before BT-157) and the gap list

State at `main`, with file and function. "Done" means implemented in the scratch copy for BT-157, not merged.

| # | Gap | Size | Tier | State |
|---|-----|------|------|-------|
| 1 | No tank upkeep before the pull: no healer strategy for the non-combat engine had a tank shield or heal over time node, so the first hit landed on an unprotected tank (`PriestNonCombatStrategy.cpp`, `GenericDruidNonCombatStrategy.cpp`, `ShamanNonCombatStrategy.cpp`, `GenericPaladinNonCombatStrategy.cpp`, `MonkStrategies.cpp` `GenericMonkNonCombatStrategy`) | M | core/good/expert | done: nodes plus value `healer pre pull` (`value/HealerValues.cpp`) |
| 2 | Tank upkeep needed mana above 60 percent (`PriestTriggers.cpp` Renew, Prayer of Mending, Power Word: Shield; `DruidTriggers.cpp` Rejuvenation; `MonkActions.cpp` Renewing Mist), so a healer at 40 to 60 percent mana stopped shielding the tank | S | core | done: guardrail 30 percent |
| 3 | Lifebloom, Earth Shield, Beacon of Light and Sacred Shield had no mana rule at all (`DruidTriggers.cpp` `LifebloomOnMainTankTrigger`, `ShamanTriggers.h`, `PaladinTriggers.h`) | S | core | done: same gate |
| 4 | Riptide was never kept on the tank (`HealShamanStrategy.cpp` had Earth Shield only) | S | core | done: `riptide on main tank` |
| 5 | A member 85 to 98 percent health got nothing, so a healer with full mana stood still until someone fell below 85 percent | M | good/expert | done: `healer proactive target` value, `* proactive` triggers and `CastHealerProactiveHotAction` |
| 6 | Healer did not walk to a tank it could not see unless the tank was hurt: `ReachPartyMemberToHealAction::FindHurtMemberOutOfSight` (BT-117, BT-155) only looks at members below the medium health threshold | M | core | done: `healer tank to reach` value, `reach main tank to heal` (path walk, same as BT-155) |
| 7 | The in-combat "low on mana" line fired at 25 percent, the healer's own reactive-only line is 30 | S | core | done |
| 8 | Dead real players were not raised: section 5 | M | core | done |
| 9 | Resurrection of a ghost whose body is far from the ghost: the cast targeted the ghost unit, which the core wants in range and sight of the caster | M | core | done (owner yes 2026-11-12): the cast targets the corpse (`PlayerbotAI::CastSpellOnCorpse`, `ResurrectPartyMemberAction::Execute`). Needs the core change below to work for a ghost out of sight |
| 10 | "Took damage" is read from the heal target only (the value already computed), so a hit on a member that is not the lowest is not seen | S | expert | open: a damage hook like the one `BotScenario.cpp` uses would see every hit |
| 11 | Pain Suppression, Guardian Spirit, Life Cocoon on the tank by incoming damage, not only by health (BT-129 covers the protect value) | M | good | done as BT-293 (2026-11-16, compile pending): "main tank in danger" reads the bot tank's danger level (BT-292) and fires Pain Suppression, Guardian Spirit, Ironbark or Life Cocoon at 50 percent (dangerous) or 70 (deadly). Open: holy paladin Hand of Sacrifice has no action |
| 12 | Healer positioning against ground effects and cleaves (stands where the follow code left it, 8 to 25 yd from the tank) | L | good | partly done as BT-294 (ground effects from dynamic objects); BT-291 ends the pre-pull sight walk where she gains sight instead of on the tank. Cleaves open |
| 17 | Dispels outrank every heal (ACTION_DISPEL 50 against critical heals 30) | S | core | done as BT-295 (2026-11-16, compile pending): dispels wait while a member the healer can heal now is under 35 percent; a dispel on the tank never waits |
| 13 | Out-of-combat top-ups still use expensive heals before a drink (Flash Heal, Penance in `PriestNonCombatStrategy.cpp`; Surging Mist) | S | good | open (class sheets priest-discipline 12, monk-mistweaver 21) |
| 14 | Group mana cooldowns used for the group, not only for self (Hymn of Hope, Mana Tide Totem, Innervate on another healer) | M | expert | open |
| 15 | Pre-pull waits for a bot tank's group-ready test, but a human tank's pull is read from his selected target only | S | core | known limit |
| 16 | A healer far from the group in a stale fight had no owner: the heal code skips a tank beyond sight distance, the follow code does not run while flagged (Shadowfang Keep run 7, 20 min at one spot, tank died 108 yd away) | M | core | done on `fix/healer-far-from-group` (BT-201 names the state, BT-202 walks to the tank and drops a stale flag; `strategy/generic/RejoinGroup.cpp`, `Utils/GroupRejoinPolicy.h`). Live test pending |
| 18 | A direct heal chosen by band cost three times the mana of an equal one: Flash of Light on a member 9 to 12 percent short (Slave Pens 13:02:06, 13:04:44) | M | core | done as BT-730 (2026-11-30, compile pending): scored cheap-heal swap for paladin, priest, shaman, druid (section 9); monk has one direct heal |
| 19 | Out-of-combat Flash of Light top-ups by a non-Holy paladin with a healer in the group (Underbog 13:18:19 to 13:24:19, Slave Pens 12:53:36 and 12:53:42) | S | core | done as BT-731: `paladin top up` |
| 20 | Critical band at low mana: the fast heal (Flash of Light 37.8 percent) wins over Holy Light for any member under 25 percent, even at 40 percent mana and a slow damage rate | S | expert | open: needs the member's damage rate (time to die) to choose, the swap keeps the chain's choice there |
| 21 | A healer could enter the next pull at 50 to 60 percent mana. BT-734 raises the drink start and trash ready bar to 70 by default. | S | core | implemented, live check pending |
| 22 | Two in-combat Flash of Light casts by a Holy paladin at 91 and 88 percent (Slave Pens 13:02:06, 13:04:44) were not traced to a trigger | S | core | open, inference only: no line of the Holy chain fires above 85 percent; the swap's waste guard now catches them whatever their source. Re-measure with the `[HEAL]` line |
| 23 | The proof harness holds a mark at a 60 percent mana bar while the bot's own bar is 50, and prints the holder's name without its role ("casterrino mana 52 percent" was a Protection paladin; the Underbog group had no healer) | S | tool | open: lower `READY_MANA` to the bot's bar or print the role |
| 24 | A healer did not move to regain sight of a hurt member: BT-175's walk went to the member's own position, was silent when refused, and the Wise Mari proof run (build 77, 12:54 to 12:59) logged "cannot heal Otherion at 37 percent: no line of sight (28 to 56.8 yd)" for five minutes with the healer standing still; the 10:58 run was the same at 33 yd | M | core | done as BT-883 to BT-886 on `fix/healer-sight-step`, compile pending: `healer sight member` value, `healer step into sight` action (`HealerActions.cpp`), `HealerSightPolicy.h`, `DungeonHazards`; BT-175's straight walk remains only for 20 s after the step gave up. Live check pending: see 9b |

## 5. Resurrection (owner report 2026-11-12)

**Reading.** `PartyMemberToResurrect::Calculate` (`value/PartyMemberToResurectValue.cpp`) took the first group member in
the order leader, healers, tanks, rest whose death state is CORPSE, with no resurrect request open and no group member
already casting a resurrection, and that passed `PartyMemberValue::Check`: same map, distance under twice the spell
distance (50 yd) and line of sight from the bot to the body. Why a human is skipped, in order of likelihood:

1. **Out of sight or out of range (read, strong).** A player who died around a corner, down a ramp or ahead of the group
   fails `Check`. The trigger `party member dead` is `GetTarget()` of that value, so no trigger fires, and the walk
   (`reach party member to resurrect`) is only a prerequisite of a cast on a found target. Nobody ever walks to such a body.
   The BT-155 diagnosis shows the same shape for hurt members (the leader died ahead of the group).
2. **A released player is a ghost far from the body (read).** A released player stays in death state CORPSE (the core
   sets CORPSE in `Player::KillPlayer`), but the ghost stands at the graveyard, usually outside the dungeon or beyond 50
   yd. The unit fails `Check` for the same reason.
3. **An open request is never closed (read in the core).** `Spell::EffectResurrect` returns silently when
   `IsRessurectRequested()`; `ClearResurrectRequestData` runs only on the player's answer (`HandleResurrectResponseOpcode`: a decline, or an accept),
   on a new death and when the player object is destroyed (logout). A request from an earlier cast (a bot raised him, he did not answer, or answered after the
   dialog was gone) stays, the value skips him for good (`!player->IsRessurectRequested()`), and any new cast would be
   ignored. A core change that lets the newest request win with a 60 s expiry is being made separately.
4. **Role order, not human order (read).** The old order put a dead bot healer or tank before a dead friend; it never
   preferred a bot over a human on purpose, but a human who is neither leader nor a tank sat behind every bot.
5. Not a cause: the death state of an unreleased player (CORPSE, same as a ghost), the combat resurrection edges (they are
   combat-only for druid and death knight; the other healers have the out-of-combat edge `party member dead` in the
   non-combat engine).

**Fix (BT-157).** `Utils/ResurrectPolicy.h` ranks the candidates: eligible = no open request, nobody casting on him,
within 100 yd on the same map; order = real player first, then in sight, then healer before tank before rest, then nearer.
`ReachPartyMemberToResurrectAction` walks by path (`MoveTo`) to the corpse of a released player, or to the body, out of
combat; in combat it keeps the shared reach. `ResurrectPartyMemberAction::isUseful` refuses a target with an open request
(Rebirth and Raise Ally now call it too). Tier: **core**.

**Corpse target (gap 9).** For a released player whose ghost is more than 10 yd from its body, or on another map, the spell is
cast at the corpse: target mask `TARGET_FLAG_CORPSE_ALLY` and the corpse GUID, the same two fields the client sends
(`SpellCastTargets` constructor, `SpellCastTargets::Update` finds the corpse again from the GUID). The value lists such a
member by the corpse's position and sight. The core measures no range for a corpse target (`Spell::CheckRange` reads the unit
target only), so `ResurrectPartyMemberAction::Execute` keeps the bot inside the spell's maximum range less 3 yd and in sight of
the corpse, and the shared reach action walks it there first.

**Core finding (needs the separate core change).** Every 5.4.8 resurrection of the healer classes (Resurrection 2006,
Redemption 7328, Revive 50769, Resuscitate 115178) has effect 18, `SPELL_EFFECT_RESURRECT` (read from `SpellEffect.dbc`). For a
corpse target the core resolves the owner (`Spell::SelectEffectTypeImplicitTargets`, the "workaround" that adds the owner),
and then `Spell::CheckEffectTarget` drops the owner when he is not in line of sight of the caster. Only
`SPELL_EFFECT_RESURRECT_NEW` (effect 113) has the branch "player far away, maybe his corpse near?" that accepts the corpse
instead. So a ghost at a graveyard is never raised through its corpse, by a bot or by a player, until
`case SPELL_EFFECT_RESURRECT:` joins `case SPELL_EFFECT_RESURRECT_NEW:` in `CheckEffectTarget` (`Spells/Spell.cpp`, about line
7499). Until then the corpse cast fails for a far ghost, backs off one second, and the bot walks and retries.

**Still open.** A body in the middle of a live pack: the walk starts only out of combat, but mobs that have not engaged are
not checked. A range check for corpse targets in the core.

## 6. Raids (brief)
- Same upkeep, with the raid tank list (main tank flag) instead of the party's single tank; the value reads
  `PlayerBotSpec::IsMainTank`.
- Raids need healer assignments (tank healers, raid healers), a dispel assignment and a cooldown timeline per boss; none
  exist (raids wait, owner 2026-11-08). The 25 member loops (`FindMainTank`, `DamageWindow` with 8 slots) are cheap but
  untested at that size.

## 7. Tests
`tests/test_healer_guardrails.cpp` (mana bands, pull imminence, pre-pull window, damage window) and
`tests/test_resurrect_policy.cpp` (eligibility and order), `tests/test_heal_choice_policy.cpp` (cheap-heal swap, 20 tests) and `tests/test_tank_offheal_policy.cpp` (off-heal and top-up thresholds). `tests/test_stuck_member.cpp` and `tests/test_group_rejoin.cpp` (far clocks, walk windows, stale flag). `bash tests/run.sh`: 1920 tests, 0 failed (2026-11-30). Game-side code is
syntax-checked only (g++ `-fsyntax-only`), not built or run.

## 8. Live test plan (Deadmines, priest healer)
See the hand-off report; summary: run it with the disc priest healer and a bot tank, with a debug log of the action
queue, and check, in order: (1) shield and Renew on the tank before the mob arrives, once per pull, none while the group
drinks; (2) shield re-cast every 15 s in the fight; (3) at 40 percent mana the shield continues, Renew-on-others stops
unless a member was hit; (4) at 28 percent the "low on mana" line appears and only reactive heals run; (5) the healer
steps back into sight when the tank goes around a corner; (6) the owner dies out of sight: the priest walks to the body and
raises him once; (7) no second cast while the request is open.

## 9. Mana plan (2026-11-30, BT-730 to BT-732)

**What a good healer does with mana.** Heals over time and shields on the tank first (section 1); a direct heal sized to the
deficit: the cheap cast for a small or medium deficit, the fast expensive cast only for a member about to die; out of combat
the cheapest heal that covers, then the drink. Below 40 percent mana in a fight every non-critical heal is the cheapest one that
covers (**core**); with mana to spare an expensive heal is not cast on a deficit it would waste (**core**); a member under the
critical threshold gets the fast heal whatever the mana (**core**), with the damage-rate refinement left to the **expert** tier
(gap 20).

**The Flash of Light finding (the lead's open item 1).** Facts from `logs/proof/outland-slave_pens.headless.probe3.client.log`
and `outland-underbog.headless.probe3.client.log` (the client log carries `HEAL`, `POWER` and `EVT unit ... hp_pct` lines; the
health before a heal is maximum health minus the health that landed):
- Slave Pens, guid 148 (Casterrino, Holy after the `randomize` at 12:53:47): four Flash of Light casts. 12:53:36 on itself
  (52 percent health, mana 56 to 19 percent) and 12:53:42 on Lavinia (52 percent, mana 43 to 10 percent) happened before its
  randomize and out of combat (`combat=0`), right after the `.revive` that leaves a member at 50 percent. 13:02:06 landed 496
  of 5729 on Asca (91 percent) and 13:04:44 landed 655 of 10758 on itself (88 percent), both in combat with mana at 98 percent
  (the probe run gives the healer a 22000 mana pool, so no mana rule could act).
- Underbog: Casterrino (guid 148) is the **Protection** paladin of the group ([TANK] lines, Avenger's Shield, Consecration) and
  Asca (170) the **Retribution** paladin (Templar's Verdict, Crusader Strike, Divine Storm); the group had **no healer**. Of the 12
  Flash of Light casts in the run, the four at 51 to 56 percent (13:18:19 to 13:18:24, before the finder queue at 13:18:38) are
  theirs, out of combat in the city right after the revive; 13:24:19 (52 percent, Casterrino on Asca) is the same shape.
- Cause for the 51 percent casts: `GenericPaladinNonCombatStrategy.cpp` gave every non-Holy paladin three Flash of Light lines
  ("party member medium, low, critical health", rank 26) with no look at a healer, and a Retribution or Protection paladin
  knows no Holy Light (class sheet retribution), so Flash of Light was its only heal. Not a Holy chain fault: `HealPaladinStrategy.cpp`
  puts Holy Light above Flash of Light in every band under 85 percent (rank LIGHT_HEAL + 9 over + 8 at 51 percent), and the
  critical-band Flash of Light (rank + 4.5) needs a member under 25 percent. Checked against the code: no other trigger of the
  Holy set, the shared paladin set or the dps offheal set (Retribution and other hybrids only) casts Flash of Light above 85 percent.
- Not explained (inference, gap 22): the two in-combat casts at 91 and 88 percent. Candidates: a trigger result and the target
  value read at different moments (the party heal target is cached for a tick) after a heal landed; the Selfless Healer free
  Flash of Light (the aura 114250 is on the Retribution paladin in the log, not on the healer). The waste guard catches both
  shapes whatever the source, and the `[HEAL]` line says which spell replaced which.
- The brief's "healer mana 52 percent between pulls" (`holding for ready: casterrino mana 52 percent`) is the proof harness
  (`pullsync.py`, bar 60) waiting for the Protection paladin, not a healer.

**The swap (BT-730).** `Utils/HealChoicePolicy.h` (pure, 20 tests in `tests/test_heal_choice_policy.cpp`): options are the
class's direct heals the bot can cast now, each with its cost (SpellPower.dbc, percent of base mana) and its heal on this target
(the core's own bonus pipeline, `GenericSpellActions.cpp` `EstimateHeal`). Order: an option that covers at least 60 percent of
the missing health beats one that does not; among covering options the cheapest, then the bigger heal, then the faster cast;
when none covers, the most health per mana. A swap only goes to a cheaper spell, only for a chain heal that is in the class table,
and a free Flash of Light (three Selfless Healer stacks) stays. Tier core, no skill gating.

| Class | Spells in the table (percent of base mana) | Same mistake before? |
|-------|---------------------------------------------|----------------------|
| Paladin | Holy Shock 8.0, Holy Light 12.6, Divine Light 36.0, Flash of Light 37.8 | yes: Flash of Light at every band for a member of 91 percent (Holy), and in the out-of-combat lines (non-Holy) |
| Priest | Heal 1.9, Flash Heal 5.9, Greater Heal 5.9 | partly: the chains already put Heal first (BT-128), the out-of-combat lines start with Flash Heal and Greater Heal (gap 13) |
| Shaman | Healing Wave 9.9, Greater Healing Wave 26.9, Healing Surge 34.3 | partly: Healing Wave already ranks above Healing Surge in the chains; Greater Healing Wave stands alone in the low and medium bands (`HealShamanStrategy.cpp:73`, `:75`) |
| Druid | Nourish 10.2, Healing Touch 28.9, Regrowth 29.7 | yes: Regrowth ranks above Nourish in the low and critical bands (`HealDruidStrategy.cpp`) and Healing Touch ends the low chain; a Healing Touch with Nature's Swiftness up is never swapped |
| Monk | Surging Mist 8.8 (the only direct heal) | no choice to make |

**Between pulls (item 3).** In a five-player dungeon `DungeonDrinkTrigger` starts a healer drinking below
`AiPlayerbot.DungeonHealerDrinkMana` (70 by default), and the tank's marked trash pull waits until every healer reaches
that value. The boss bar remains 70; other mana users retain their 50 percent bar and damage dealers have a 20 s wait cap.
The group must be out of a real fight, the bot must be within 25 yd of the leader and have a drink, and
`FoodRecoveryPolicy::HoldPosition` keeps it seated until full. The owner chose the 70 percent healer bar on 2026-11-30
(BT-734); live verification is pending.

**Owner questions.**
2. Keep Flash of Light in the critical band at any mana (recommended), or let the swap pick Holy Light for a member at 15 to 25
   percent when the healer is under 40 percent mana?

## 10. The step into sight (BT-883 to BT-886, 2026-12-02)

**What a player healer does.** A member drops behind a wall, up a rim or round a pillar; she does not wait for him to come
back and does not run to his feet. She looks for the nearest place from where she sees him (and, if she can, the tank), walks
there by the way a player would, and heals; she keeps out of the boss's ground effects on the way. If there is no way, she
says so and goes on healing the rest.

**What was missing (read from the run, BT-883).** The module had a sight step only for the tank's mark (`MarkHealerMoveIntoSight`,
BT-204/BT-290). For a hurt member BT-175 returned him as "healer tank to reach" after 5 s under 60 percent, and
`HealerReachTankAction` walked to his own position: with the member on a rim reached by another route the path is incomplete
or long, `MoveTo(tank, 0)` refuses, and nothing was logged. Inference, not proven: the cause of the refusal in the run is not in
the logs (the action logged no refusal). The new action logs it.

**How it works.**
1. `HealerSightMemberValue` (`value/HealerValues.cpp`, cached 1 s, reads at most 12 members, sight tests only for members
   under their tier's line) keeps the time each member has been unseen (`UnseenTracker`, 8 slots) and returns the one to step to
   (`HealerSightPolicy::Choose`: tank first, then the least health). Null while she sits, has no mana, or gave up.
2. `HealerTankOutOfSightTrigger` fires on that value as well as on the tank-to-reach value; every healer strategy lists
   "healer step into sight" (relevance 16) next to "reach main tank to heal" (15). Heals (20 and above) still win.
3. `HealerStepIntoSightAction::Execute` (`actions/HealerActions.cpp`): looks again before walking, leaves a launched walk alone
   for 8 s while she moves, searches at most every 4 s, builds 36 spots on rings round the member, keeps those that see him
   (spot-to-member sight test), notes whether they see the tank (the tank is found by the group, not by the "main tank" value,
   which drops a tank out of her sight; the member is found again by guid on her own map, because the value is cached), drops those within 2 yd of a hazard, orders them (both sight,
   then nearest), asks the navmesh for a complete path to the best four, rejects a path that crosses a hazard, is more than
   3 times the straight line plus 20 yd, or over 90 yd, and walks the first that `MoveTo` accepts. With no spot it falls back to
   `ReachCombatTo` (path, BT-858 fallback), but only when no hazard is live; BT-175's straight walk and the walk to the tank also wait while a hazard is live and the step owns the walks. When nothing walks, or after 5 searches for one
   member without ever seeing him, it gives up for 20 s (BT-175's walk resumes) and logs why.
4. Hazards: `DungeonHazards` (`strategy/dungeons/DungeonHazards.h`) collects the live shapes of the map's dungeon strategy.
   Only `MopTjs::CollectHazards` is connected (Temple of the Jade Serpent: Sha residue, Wise Mari's waters, Liu's waves,
   Touch of Nothingness); every other map answers none. Another dungeon plugs in by adding its collector there.

**Log lines (all `[HEAL]`).**
- `<healer> steps into sight of <member> at <pct> percent (<no line of sight|out of heal range>, <yd> away): <how>, walks <yd>, <yd> from him` at most once per 10 s;
- `<healer> gives up stepping into sight of <member> ... for 20 s: <why>`, why one of: no spot with sight of him; every spot
  with sight of him is inside a hazard; the way to a spot crosses a hazard; no complete path to a spot with sight of him; the
  text `MoveTo` refused with (BT-840); five steps and still no sight; the `ReachCombatTo` failure text.

**9b. Live check.** Wise Mari again (the first fountain platform and the north rim). Expect: after "cannot heal Otherion ... no
line of sight" within 3 to 4 s a `steps into sight` line and the healer moving to a spot within 25 yd of him; the next
`cannot heal` line gone or the member healed; with the Hydrolance and Sha residue shapes live no spot or path inside them. If
`gives up` appears, its reason is the next fix. Tests: `tests/test_healer_sight_policy.cpp`.
