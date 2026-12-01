# Gate of the Setting Sun: strategy audit (2026-12-01)

Scope: `src/strategy/dungeons/MopGss`. Scripts from the fork's `home` branch (`src/server/scripts/Pandaria/GateOfTheSettingSun`);
spell numbers from the client `SpellEffect.dbc` and `SpellRadius.dbc`. Sources: Wowhead MoP Classic NPC pages (W) and
warcraft.wiki.gg pages (WK). This dungeon was written against the core's own cone rule (45 degrees each side, see
`pandaria-ssb.md`) and checked live in the earlier passes, so most rows stand.

## Saboteur Kip'tilak (56906, `boss_saboteur_kiptilak`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Throw Explosives: Stable Munitions at random spots | 107130 -> 107144, npc 56917 / 65405 | W "throws a pack of Stable Munitions there" | RIGHT | none |
| Munition explosion: four lines along the axes | 107153 summons the bunnies 56911 / 56918 / 56919 / 56920, aura 107216, 40 yd, 2 yd either side | W "the blasts travel outward in four cardinal directions" | RIGHT | none (lane clearance 5.5 yd) |
| Sabotage: four explosives on a random player | 107268, 113645 (2 yd) at expiry | W "attaches four explosives to the back of a random player"; WK "should move away from others" | RIGHT | none (6 yd spread, 9 yd from munitions) |
| World in Flames at 70 and 30 percent, everything explodes | `WorldInFlamesEvents` at 70 and 30 (`boss_saboteur_kiptilak.cpp:127-140`) | W "reaches 70% and 30% remaining health"; WK "60%" (older text) | RIGHT (the page and the script agree on 70) | none |

Counts: RIGHT 4, WRONG 0, MISSING 0, NOT IN SCRIPT 0.

## Striker Ga'dok (56589, `boss_striker_gadok`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Prey Time: devours a nearby enemy for 5 s | 106933 / 106934 (vehicle seat), every 9 to 15 s | W "charges a nearby enemy and devours them, inflicting ... every 1 sec. for 5 sec" | RIGHT (nothing to dodge; the group heals) | none |
| Impaling Strike: half of the tank's health | 107047 | W "inflicting 50% of their total health" (Healer alert) | RIGHT (healer top-up, no ground shape) | none |
| Strafing Run at 70 and 30 percent, fire bombs along lanes | 107342, lane stalkers carry 116298 which ticks 116297 (5 yd) each second | W "strafes the platform with fire bombs" | WRONG (small): the radius was looked up on the aura, which has none, and fell back to 6 yd | looked up on 116297, clearance 6.5 yd (`STRAFE_CLEAR_RADIUS`) |
| Acid Bomb from the Disruptors | 115110 -> 114697 on a random player, 115458 (5 yd) | W "bombard the location of a random player with an acid bomb" | MISSING: no step-off rule (the earlier pass found no ground marker) | none; listed for the lead |
| Krik'thik Strikers during the run | npc 59778 | WK "Deal with Mantid Strikers during the phase" | RIGHT | none (add wave rule) |
| Fire Flak Cannon (the tower guns) | 116554 | not on W or WK | RIGHT (extra, used by the bots) | none |

Counts: RIGHT 5, WRONG 1, MISSING 1, NOT IN SCRIPT 0.

## Commander Ri'mok (56636, `boss_commander_rimok`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Viscous Fluid, 6 yd pool | channel 107078, summon 107077 -> stalker 56883, 107122 (6 yd, -10 percent damage a stack) | W "a 6 yard radius area of viscous fluid" | RIGHT | none (7.5 yd clearance) |
| Frenzied Assault, cone in front, every 0.25 s | 107120 -> 107121 (target 110, 9 yd, 7.5 s) | W "inflicting 50% of his normal melee damage to all targets" | RIGHT (45 degrees each side as the core hits) | none |
| Krik'thik Swarmers and Saboteurs | 115052, 116621 | W "Reinforcements keep arriving" | RIGHT | none (tank picks them up) |
| Bombard | 120559 -> 120202 every 1.5 s | W "throws a volley of bombs around itself" | RIGHT (raid damage, no position) | none |
| Bomb stalkers over the ramp | 106875 -> 106874 (5 yd) | not on W or WK | RIGHT (extra, live-found) | none |

Counts: RIGHT 5, WRONG 0, MISSING 0, NOT IN SCRIPT 0.

## Raigonn (56877, `boss_raigonn`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Phase 1: Impervious Carapace, hit the Weak Spot from the cannons | 107118, Weak Spot 56895, artillery 59819 | W "Reduces damage to Raigonn by 99% until his Vulnerability is destroyed"; WK "use the cannons to launch onto Raigonn" | RIGHT | none |
| Battering Headbutt on the doors | 111668 -> 111671 (10 yd) | W "dealing heavy Physical damage to enemies within 10 yards" | RIGHT | none (14 yd clearance) |
| Engulfing Winds | 107274 -> 107275 (3 yd), npc 56928 aura 107278 -> 107279 (5 yd every second) | W "creates a damaging tornado at a targeted location" | RIGHT | none (7 yd clearance) |
| Screeching Swarm | 111600 absorbs healing, 1 s periodic damage | W "absorbs healing, deals Shadow damage" ; WK "detaches after 10 seconds ... enemies within 20 yards" | RIGHT for what the script casts; the detach is NOT IN SCRIPT | none |
| Phase 2: Fixate on a random player, 15 s | 111723 | W "Raigonn fixates on a random player for 15 seconds" | RIGHT | none (the fixated bot runs) |
| Stomp, Frenzy stacks | 111728 (100 yd damage), `EVENT_STOMP` | W "Deals Physical damage to all nearby enemies. Each stomp adds a Frenzy stack" | RIGHT (raid damage, no position) | none |
| Broken Carapace, +300 percent damage taken | 111742 / 107146 | W "Increases Raigonn's damage taken by 300%" | RIGHT (burst window, no rule) | none |
| Hive Mind on the Protectorate | 107314 | W "boosts nearby Protectorate attack speed" | RIGHT (no rule needed) | none |

Counts: RIGHT 8, WRONG 0, MISSING 0, NOT IN SCRIPT 1.

## Totals

RIGHT 22, WRONG 1, MISSING 1, NOT IN SCRIPT 1.

## Heroic only

The pages give no mechanical change for heroic (loot only); numbers rise. Same spell ids and shapes.

## Not verified

- The rope descent and cannon clicks were verified live in earlier passes and not re-run here.
- Whether the Acid Bomb leaves a visible ground marker in the client (the earlier pass found none on this core).
- The running binary was assumed to be built from `home`.
