# mod-aware-bots

[![License: GPL-2.0-or-later](https://img.shields.io/badge/license-GPL--2.0--or--later-blue)](LICENSE)
[![Core: SkyFire 5.4.8](https://img.shields.io/badge/core-SkyFire%205.4.8%20(18414)-informational)](https://github.com/ProjectSkyfire/SkyFire_548)
[![Release](https://img.shields.io/github/v/release/sardi-dev/mod-aware-bots?include_prereleases)](https://github.com/sardi-dev/mod-aware-bots/releases)
[![Unit tests: 1,700+](https://img.shields.io/badge/unit%20tests-1%2C700%2B-brightgreen)](tests/)

**Player bots for SkyFire 5.4.8 that play like people, not like pets.**

A few hundred bots with their own plans make a small server feel alive: they quest, fill your dungeon finder queue,
fight battlegrounds with a plan, climb an arena ladder, trade what they earned and remember who was kind to them.
You lead them like players, with marks, roles and party chat, not a page of commands.

| 34 | 47 | 20 | 6 | 1,750+ | ~300 |
|:--:|:--:|:--:|:--:|:--:|:--:|
| specialisations | dungeon strategies | raid strategies | battleground playbooks | unit tests | bots in daily use |

## What we do better

- **They live; you lead.** Bots act on their own plans and follow your marks and roles, no command lists.
- **Nothing is free.** No autogear or cheats: bots pay for repairs and training and wear what they earned.
- **A real market.** Auction house goods were really looted or crafted, and bought with earned gold.
- **Battlegrounds with a plan.** A playbook per map, a leader bot, and call-outs such as `inc bs 3` understood.
- **Manners and memory.** Bots greet, wait for loot, say goodbye, and remember who was kind to them.
- **Skill you can feel.** Expert, good and casual bots, playing class sheets written from player guides.
- **Optional AI orchestrator.** Chat and battleground strategy through OpenRouter, with fallbacks and a budget cap.
- **Built to be trusted.** 1,700+ unit tests, a scenario harness, risky systems off by default.

## Everything the bots do

✅ Ready &nbsp;&nbsp; 🛠️ In development (off by default where marked)

| Area | ✅ Ready | 🛠️ In development |
|------|---------|-------------------|
| World life | Random bots, roaming with purpose, breaks and log-offs, full activity near humans, bot guilds, skill tiers (20 percent expert, 60 good, 20 casual), no cheats or free upkeep, random bot passwords, bows, guns and wands equipped in the main hand | Weekly promotion of a bot's skill tier by real experience, never by level (`AiPlayerbot.SkillTiers.Promotion.Enable`, off by default), tier hints in how bots greet and duel (`AiPlayerbot.SkillTiers.Lines.Enable`, off by default), a mild lean toward busy areas for grind spots, camps and flight zones, with online player levels protected (`AiPlayerbot.SpreadWeighting.Travel.Enable`, off by default), completed quest backlog handling with usable gear rewards favoured, a capped flight-path wait and far completed quests dropped after 3 days (`AiPlayerbot.QuestBacklog.Enable`, off by default), gear shopping errands for empty or very poor slots (`AiPlayerbot.GearErrand.Enable`, off by default), town errands instead of fights while resurrection sickness lasts and a way out of death loops (drop the quest, leave the zone's grind spots for a while; `AiPlayerbot.DeathGuard.SicknessErrands` and `AiPlayerbot.DeathGuard.LoopDeaths`, off by default), a watchdog for a bot left alive at zero health, retired talents swapped for the configured pick at login (`AiPlayerbot.RetiredTalents`, empty by default), travel across continents, a back-off for quests that keep failing, a walk loop guard (a goal or errand NPC the bot cannot reach ends the task, a short pause, other work), a longer hand-in hold at a spot where trips keep giving up and tower ramp walks to docks, city errands, training at trainers, gear upgrades, summons and meeting stones, duel spots, stuck recovery, a higher-level starting batch |
| Groups and dungeons | Goal-based invites, travel to your group, alt bots, dungeon finder fill (tanks within a level of you), finder manners, group role poll answers and kick votes, dungeon chat, a voice per bot | Tanks and healers of a player's group from the good and expert bots (`AiPlayerbot.SkillTiers.OwnerGroupRoles.Enable`), leading by marks, loot manners, dead bots that wait for a resurrection or walk back, damage warriors that wait for the tank, tank rescues that stay with the group, damage dealers and healers that spread in sight of the pull and walk to fights they cannot see, crowd control marked by the tank before big pulls, bot-led dungeon runs (a run that cannot reach a boss ends and rests the dungeon), bots forming groups in LFG chat, leftover bot groups breaking up, ledge recovery, strategies for 57 dungeons, including The Blood Furnace, The Slave Pens, Mana-Tombs, Shadow Labyrinth, Old Hillsbrad Foothills, The Shattered Halls, The Steamvault, The Botanica, The Arcatraz and The Black Morass (In development) |
| Classes and roles | Rotations for all 34 specialisations | New bots pick the tank or healer spec their level band is short of, class sheets from player guides, talents and glyphs, tank, healer and damage role sheets, smart dispel timing |
| Raids | | Strategies for 20 raids, every cheat removed, a strategy for Terrace of Endless Spring on the two normal difficulties |
| Battlegrounds | | Queue fill, 6 map playbooks, a leader bot, call-outs, a human call-out reader, seen-only enemy intel, a flag strike group that pushes through to the stand; Silvershard Mines, Deepwind Gorge, Tiger's Peak and Temple of Kotmogu rules in the core patches |
| Arenas | | Named 2v2 bot teams with a rating ladder, a ladder NPC, ladder news, a JSON snapshot, team play |
| Duels and PvP | | 1v1 engine, enemy awareness, smart interrupts and defensives, fake casts, burst windows, kill windows, class PvP packages |
| Economy (off) | | Auction selling and buying, mail, a price table from game data, a gold reserve for upkeep, profession materials kept only up to a bag-scaled cap for actively leveled skills, trial limits or a share of bots by level, soak measurements with trip and listing counters, auction trips by the bot's own flight paths, auction bidding, holding eligible bind-on-equip gear for auction instead of selling it to a vendor (`AiPlayerbot.Auction.GearHold.Enable`, off by default), bags bought before gear to a level target (replacing the smallest bag), buying gear for empty slots, recipe purchases on vendor trips, crafting visits that raise profession skills from what bots carry, bank errands that deposit, economy tools |
| Social life (off) | | Liking score per human, playstyles, shared-quest group offers, emote replies, privacy and wipe, trial limits, soak summary by cause, trade chatter that names real listings and recipes |
| Bug Squad (off) | | 20 test bots on their own accounts, one team per continent and one faction per team (a tank, a healer and three damage dealers per group of five, all 11 classes, worgen, goblin and pandaren included), two guilds, kept out of the random pools and of every social, economy, duel, finder, battleground and arena system (`AiPlayerbot.BugSquad.Enable`, off by default, read at the server start: changing it or the roster keys takes a restart). Their accounts sit in the random account list on purpose, because the random bot AI keys on it, which departs from the wording of the test bot decision (never part of the random population); they are excluded from everything else a random bot is part of. Zone placement and sweeps follow |
| AI layer (off) | | Player-to-player chat with human timing, a 95% reply roll when addressed in local chat, a configurable 60% floor for open questions and greetings, greeting waves, logged silent rolls and command skips, answers based on current activity and equipped gear, openers, honest "I am a bot" answers, battleground strategy, memory, rule-based fallback, budget cap, privacy filter, admin commands |
| Quality | Unit tests, sidecar and round-trip tests, scenario harness, performance monitor, less path work while a combat move is pending, periodic gear summary log (`AiPlayerbot.GearStat.Enable`, on by default; `AiPlayerbot.GearStat.Minutes`), tagged logs, core gap list, uninstall SQL, zone and water checks for far places read from the terrain files instead of loading map grids, level 1 bots kept out of start areas that are closed on foot | Lighter core updates for bots no player can see (`AiPlayerbot.SlowInactiveBots.Enable`, off by default), a log line for slow bot AI updates with their slowest step (`AiPlayerbot.SlowAiLogMs`, off by default) |

Details for every feature: [docs/FEATURES.md](docs/FEATURES.md). How we compare with mod-playerbots:
[docs/COMPARISON.md](docs/COMPARISON.md).

## Roadmap

```mermaid
flowchart LR
    A["0.1.0<br/>Released<br/>Living world bots"]:::done --> B["0.1.x<br/>Easy install<br/>anywhere"]:::now
    B --> C["0.2<br/>Battlegrounds and<br/>duels proven live"]:::now
    C --> D["0.3<br/>Economy and social<br/>life on by default"]:::now
    D --> E["0.4<br/>Arenas<br/>for humans"]:::next
    E --> F["0.5<br/>Raids<br/>live"]:::next
    F --> G["0.6<br/>500+ bots"]:::next
    G --> H["1.0<br/>Stable"]:::goal
    classDef done fill:#2e7d32,stroke:#1b5e20,color:#ffffff
    classDef now fill:#f9a825,stroke:#f57f17,color:#000000
    classDef next fill:#546e7a,stroke:#37474f,color:#ffffff
    classDef goal fill:#1565c0,stroke:#0d47a1,color:#ffffff
```

| Stage | What it brings | Status |
|-------|----------------|--------|
| 0.1.x | CI build on upstream SkyFire, a living world config profile, config cleanup, contributing guide | 🟡 In progress |
| 0.2 | Every battleground playbook proven live, Temple of Kotmogu and Deepwind Gorge playbooks, 1v1 round two, PvP packages for every spec | 🟡 In progress |
| 0.3 | Economy and social life on by default, trade chat that names real goods and recipes, bank errands, recipe buying | 🟡 In progress |
| 0.4 | Humans queue against ladder teams, 3v3 and 5v5, crowd control chains, peel and map hazards | ⚪ Planned |
| 0.5 | Raid runs with bot groups led by a human, tank swaps and healer assignments | ⚪ Planned |
| 0.6 | 500 bots and more, with activity scaling and measured limits | ⚪ Planned |
| 1.0 | Stable configuration, checked on more than one server, core hooks upstream | 🔵 Goal |

The AI layer grows along the way, with duel decisions next. Full plan: [docs/ROADMAP.md](docs/ROADMAP.md).

## Quick start

```sh
git clone https://github.com/ProjectSkyfire/SkyFire_548.git && cd SkyFire_548
git checkout -b bots f61bd333aa                     # the base commit in patches/README.md
git clone https://github.com/sardi-dev/mod-aware-bots.git modules/mod-aware-bots-548
git am --keep-cr modules/mod-aware-bots-548/patches/*.patch
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DAWARE_BOTS=ON && cmake --build build
```

Then load `sql/playerbots/` into a `playerbots` database and copy `conf/playerbots.conf.dist` next to
`worldserver.conf`. The full guide is [docs/INSTALL.md](docs/INSTALL.md).

**Good to know:** start with 100 to 300 bots and the [living world profile](docs/INSTALL.md#5-the-living-world-profile);
keep the AI sidecar on a private network (it has no authentication); built and run on Linux.

## Be an early tester

Every 🛠️ feature above gets better with reports from real servers. Install it, let a few hundred bots loose, and tell us
what they did: open an issue with the module's log lines, or a pull request (run `tests/run.sh` first). Your server
shapes 0.2.

## Credits

GPL-2.0-or-later, see [CREDITS.md](CREDITS.md). Built on [mod-playerbots](https://github.com/mod-playerbots/mod-playerbots)
and its [Legends of Azeroth Pandaria 5.4.8](https://github.com/Legends-of-Azeroth/Legends-of-Azeroth-Pandaria-5.4.8)
version, whose authors built the engine this module stands on. No game client data is part of this repository.
