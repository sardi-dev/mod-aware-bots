# Stormstout Brewery: strategy audit (2026-12-01)

Scope: `src/strategy/dungeons/MopSsb`. Scripts from the fork's `home` branch (`src/server/scripts/Pandaria/StormstoutBrewery`);
spell numbers from the client `SpellEffect.dbc` and `SpellRadius.dbc`. Sources: Wowhead MoP Classic NPC pages (W) and
warcraft.wiki.gg boss pages (WK). The module was first written against older scripts and against the retail cone angles in the
spell data; this core does not read those angles (see the first row).

## The cone rule of this core

`Spell::SelectImplicitConeTargets` takes every cone target type (24, 59, 60, 104, 110 ...) as `M_PI / 2` through
`WorldObject::isInFront` / `Position::HasInArc`, which halves it: 45 degrees to each side of the caster's facing, whatever the
spell data says. Ground Pound (106808, target 104), Carrot Breath (112945, target 60) and Gushing Brew (106560, target 60)
therefore hit 90 degrees in total. Target type 60 has no entry condition in the world DB, so it hits every unit in the cone.

## Ook-Ook (56637, `boss_ook_ook`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Ground Pound, frontal cone on the victim, every second for 3 s | 106807 channelled with the facing locked on the victim (`PrepareChanneledCast`), trigger 106808, 30 yd | W "pounds the ground every 1 sec. for 3 sec, inflicting ... Physical damage to all enemies within a 45-degree cone"; WK "45-degree frontal cone" | WRONG: half angle 0.48 rad (the 35 degree retail cone) against 45 degrees each side in the core | half angle `MopSsbPolicy::GROUND_POUND_HALF_ANGLE` (45 degrees + 0.15 rad) |
| Going Bananas at 90, 60, 30 percent, more barrels | 106651, `GetNextBananasPct` | W "At 90%, 60%, and 30% health remaining, Ook-Ook goes bananas!" | RIGHT | none (the barrel lanes already cover the waves) |
| Rolling Barrel, explosion on contact | npc 56682, 106769 / 107016 (1 to 2 yd), 107351 (5 yd), `IsBarrelBlocked` | W "Rolling Barrels inflict ... Physical damage to players on contact" | RIGHT | none (lane of 3.5 yd half width, 14 yd ahead) |
| Barrel Toss (named in the task) | 106847 -> 106848, thrown every second by the Hozen Hollerers (`EVENT_BARREL_TOSS`), the thrown barrel is the Rolling Barrel above | W "Ook-Ook's entourage periodically throw Rolling Barrels" | RIGHT | none |
| Ook Barrel (named in the task) | no spell of that name in the script | not on W or WK | NOT IN SCRIPT | none |

Counts: RIGHT 3, WRONG 1, MISSING 0, NOT IN SCRIPT 1.

## Hoptallus (56717, `boss_hoptallus`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Carrot Breath, beam that turns in a circle, knockback | 112944 + stalker 59018 that walks a half circle in 16 steps (`npc_carrot_breath_stalker`), Hoptallus faces it; 112945 every 500 ms, 30 yd, 15 s | W "Hoptallus slowly turns in a circle spewing vile carrot juices"; WK "20-degree cone" | WRONG: half angle 0.49 rad against 45 degrees each side, and no lead for the sweep (about 0.55 rad a second) | `MopSsbPolicy::CARROT_HALF_ANGLE` (45 degrees + 0.6 s of sweep + 0.1 rad) |
| Furlwind, spin, damage every second, slow | 112992, trigger 112993 (8 yd) | W "Hoptallus spins in a rapid circle"; WK "hitting nearby units ... every second" | RIGHT | none |
| Explosive Hopper: 5 s fuse, 10 yd blast, knock down | 114290 + 114291 (10 yd) | W "If a Hopper reaches its target, it hops madly then explodes"; WK "within 10 yards" | RIGHT | none (circle while the fuse burns, skull on the nearest hopper) |
| Shrill Screech: Hoplings, Hoppers, Boppers | `EVENT_SCREECH` every 30 s | WK "periodically calls for help" | RIGHT | none (generic target selection) |
| Big Ol' Hammer, Smash! (3 charges, destroys Hoppers within 6 yd, hurts Boppers) | npc 59539 dropped by a Bopper, 111662 / 111666 | W "Slam the Big Ol' Hammer into the ground and knock up all nearby virmen"; WK "use the Big Ol' Hammer to deal with the adds" | MISSING: bots never pick up the hammer | none; needs a use-object action and a charge-using rule (not a strategy edit), listed for the lead |

Counts: RIGHT 3, WRONG 1, MISSING 1, NOT IN SCRIPT 0.

## Yan-Zhu the Uncasked (59479, `boss_yanzhu`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Bloat: two stalkers ride the player and breathe Gushing Brew | 106546 -> `spell_bloat_aura` summons 2 stalkers 59482 with 106549, trigger 106560 (8 yd, cone, target type 60) | W "Yan-Zhu infuses a random player with an excessive quantity of brew"; WK "knocks back targets in a 10-degree cone on either side" | WRONG: half angle 0.23 rad against 45 degrees each side | `MopSsbPolicy::BLOAT_HALF_ANGLE` (45 degrees + 0.35 rad) |
| Blackout Brew, stacks stand still, 10 stacks stun | 106851 (60,000 to all), `spell_blackout_brew` | W "Moving or jumping removes stacks, and 10 stacks stun the player" | RIGHT | none (step at 6 stacks) |
| Bubble Shield, eight bubbles, 10 percent each | 106563 / 147333, npc 65522 | W "Gives Yan-Zhu eight bubbles, each reducing damage taken"; WK "Take out the bubbles that surround the boss" | RIGHT | none (ranged non-healers pop them) |
| Yeasty Brew Alemental, Ferment | npc 59494, 106859 / 114451 | W "A beam from an alemental to Yan-Zhu. Standing between them intercepts it" | RIGHT | none (skull on the alementals) |
| Carbonation, Fizzy Bubbles | 115003 -> 114386 below caster z + 4.9, npc 59799 click 114459 | W "Frost damage to enemies near the ground, which also stops their attacks and spells"; WK "grab a Fizzy Bubble to fly" | RIGHT | none |
| Wall of Suds, Sudsy | npc 59512, 114466; 114468 | W "Stuns players standing in the wall"; WK "Use it when he casts Wall of Suds" | RIGHT | none |
| Brew Bolt on a target when nobody is near him | 114548 | W "increases magic damage taken by the target by 10% for 6 sec" | RIGHT | none (the tank stays on him) |

Counts: RIGHT 6, WRONG 1, MISSING 0, NOT IN SCRIPT 0.

## Totals

RIGHT 12, WRONG 3 (one cause: the cone angle), MISSING 1, NOT IN SCRIPT 1.

## Heroic only

Numbers rise (WK table: Brew Bolt 50,000 to 80,000, Bloat 20,000 to 50,000, Blackout Brew 15,000 to 30,000, Carbonation 1,000 to
10,000 a second, Wall of Suds 50,000 to 100,000 per tick). Same spell ids, same shapes.

## Not verified

- The Tracking Carrot's sweep speed (0.55 rad a second) is estimated from the 16 steps at the creature's run speed; no sniff.
- Whether the Bloat stalkers share one facing or sit on opposite seats: the rule reads each stalker's own orientation.
- The running binary was assumed to be built from `home`.
