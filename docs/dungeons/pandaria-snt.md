# Siege of Niuzao Temple: strategy audit (2026-12-01)

Scope: `src/strategy/dungeons/MopSnt`. Scripts from the fork's `home` branch (`src/server/scripts/Pandaria/SiegeOfNiuzaoTemple`);
spell numbers from the client `SpellEffect.dbc` and `SpellRadius.dbc`. Sources: Wowhead MoP Classic NPC pages (W) and
warcraft.wiki.gg pages (WK). This strategy was written against the core's own numbers and tuned in live runs (the `w48` to
`w52` notes in the source), so no cone rule is involved: every shape here is a circle or a line.

## Vizier Jin'bak (61567, `boss_vizier_jinbak`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Sap Puddle grows, touching it shrinks it and puts Sap Residue on the player | npc 61613, 120593 (3 yd in the data; the script scales the 4 yd Sap Residue check by the puddle size), 119941 (stacking DoT), grow 119942 | W "The Sap Puddle grows over time ... touching it also makes it shrink"; WK "Move into the puddle to shrink it, and don't stay in it too long" | RIGHT | none (damage dealers soak while their own residue is low, leave at 3 stacks) |
| Sap Globules (three) congeal with the puddle | npc 61623 | W "Sap Globules try to congeal with the Sap Puddle, increasing its size"; WK "Kill the three Sap Globules before they reach the pool" | RIGHT | none (globule kill rule with a leash) |
| Detonate: damage by puddle size | 120001 channel, 8500 per Grow stack (`spell_jinbak_detonate`) | W "inflicting damage based on the size of the Sap Puddle" | RIGHT | none |
| Tank holds him near the middle | module leash 24 yd | WK "Hold Vizier Jin'bak near the middle of the room" | RIGHT | none |

Counts: RIGHT 4, WRONG 0, MISSING 0, NOT IN SCRIPT 0.

## Commander Vo'jak (61634, `boss_commander_vojak`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Thousand Blades, 8 yd spin | 120759 channel, 120760 (8 yd) | W "Spins and hits all targets within 8 yards"; WK "move away when he casts Thousand Blades" | RIGHT (the 8 yd fallback equals the damage spell, 10 yd clearance) | none |
| Dashing Strike at a random player | 120789 -> 120800 (8 yd) with knockback of the target | W "charges a random enemy player, inflicting ... Physical damage to all enemies passed through"; WK "move out of his charge path" | RIGHT | none (lane to the target, the target itself is excluded) |
| Rising Speed, +15 percent attack speed every 2 s | 120758 | W "increasing his attack speed by 15% every 2 sec" | RIGHT (tar and Thousand Blades reset it; no ground rule) | none |
| Caustic Tar kegs thrown by the group | keg npc 61817, 123032 / 123039 | W "Players can throw tar kegs, which Li and Lo Chu prepare"; WK "use tar on him to remove Rising Speed" | RIGHT (throw rule keeps 8 yd from allies) | none |
| Unstable Blast of the Sik'thik Demolisher | 121981 (16 yd) | W "explodes when damaged or killed, inflicting ... to all targets within 16 yards" | RIGHT | none |
| Amberwing Bombard, 4.5 yd circles at random player spots every 1.5 to 3 s for 15 s | 120199 (instant, missile) -> 120200 (4.5 yd) at the target's spot | W "fires a volley of explosives at random enemy locations every 1.5 sec. for 15 sec" | MISSING: the cast is instant and the missile in flight is not readable, so no step-off rule (stated in the source header) | none; listed for the lead |

Counts: RIGHT 5, WRONG 0, MISSING 1, NOT IN SCRIPT 0.

## General Pa'valak (61485, `boss_general_pavalak`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Blade Rush: sword on a player's spot, then a charge | 124278 summons stalker 63720, 124290 (4 yd, 175000), charge 124312 and 124317 (8 yd, 277500, knockback) | W "175000 Physical damage to all players within 4 yards on impact ... 8-yard radius with knockback" | RIGHT | none (9.5 yd disc and a 3.5 yd lane) |
| Tempest, raid pulse, absorbs the next 45,000 healing | 119875 (60 yd) with 119875 effect 1 (absorb healing) | W "inflicting ... Nature damage to all players within 60 yards ... negating the next 45000 points of healing" | RIGHT (unavoidable, healer check) | none |
| Bulwark at 65 and 35 percent, broken by the thrown Siege Explosive | 119476; the carried bomb 119388, throw 119393 -> 119395 (7 yd) | W "absorbing 9000000 damage"; WK "DPS should use the bombs to get the shield down" | RIGHT | none (pick up, throw at the boss, the rest hit him) |
| Siege Explosive from the sappers: arms, then 7 yd blast | 119702 armed, 119703 (7 yd) | W "arm themselves after 3 seconds ... 7-yard radius" | RIGHT (the script arms after about 5 s, the module reads the timer) | none |
| Serrated Blade from the Sik'thik Soldiers | 119840 | W "7500 Physical damage every 3 seconds for 12 sec ... stacks" | RIGHT (tank picks up the soldiers) | none |

Counts: RIGHT 5, WRONG 0, MISSING 0, NOT IN SCRIPT 0.

## Wing Leader Ner'onok (62205, `boss_wing_leader_neronok`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Caustic Pitch, ground pool | 121442 -> 121443 (2.5 yd damage, 3.5 yd slow) | W "inflicts 40000 Nature damage every 1 sec"; WK "Avoid standing in the yellow pools" | RIGHT (5 yd clearance, the tank stays in melee) | none |
| Quick-Dry Resin, jump to break it | 121447 (7500 Fire a second, 6 s encase) | W "Jumping counteracts this effect"; WK "Jump if he casts Quick-Dry Resin on you" | RIGHT (hop about once a second) | none |
| Gusting Winds, interrupt it | 121282 / 121284 channel, interruptible only while it runs | W "Gusting Winds (interruptible)"; WK "The first player to reach him must interrupt his cast" | RIGHT | none |
| Treacherous Winds: flies to the far end twice | 70 percent and later flights | W "Twice during the fight ... flies to the other end of the bridge" | RIGHT (regroup rule on the bridge) | none |
| Hurl Brick on a victim out of melee range | 121762 | W "inflicting Physical damage equal to 100% of his weapon damage"; WK "always stay within his melee range" | RIGHT | none |

Counts: RIGHT 5, WRONG 0, MISSING 0, NOT IN SCRIPT 0.

## Totals

RIGHT 19, WRONG 0, MISSING 1, NOT IN SCRIPT 0.

## Heroic only

The pages give no mechanical changes for heroic (loot only); numbers rise (the module header notes a Bulwark of 4,000,000 on one difficulty and 6,000,000 on the other). Same ids and shapes.

## Not verified

- This pass re-checked the radii and ids against the DBC and the source pages; it did not replay the script line by line, so the
  rows that cite script behaviour rest on the earlier passes' notes in the source.
- The Amberwing missile's flight time (no rule is possible without it).
- The running binary was assumed to be built from `home`.
