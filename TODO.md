# Known issues and tech debt

## Bug Squad (2026-12-09)

- **Only syntax-checked in the module clone.** Location: `src/Manager/BugSquad.cpp`, the guard sites and the wiring in
  `RandomPlayerbotMgr.cpp`. The pure roster policy has unit tests and every changed file passes the syntax check against the
  core headers, but the first server build and the first start with `AiPlayerbot.BugSquad.Enable = 1` are still to be read.
- **Stranded characters fill their account.** Location: `BugSquad::CreateCharacters`. Squad characters are matched to roster
  slots by the seat saved when they were made (the event row `squad_seat` = slot + 1 in `playerbots_random_bots`) and only while
  they still fit the slot (class and race). After a change of sizes or of `AiPlayerbot.BugSquad.Faction.*` the characters that no
  longer fit are left alone and logged as `[SQUAD] character <guid> ... no longer fits a roster slot`, and a new character is made
  for the slot, but only while its account (ten characters) has room. Operator recovery, owner-reviewed: (1) stop the worldserver;
  (2) take the guids from those log lines (never a guid the log says is matched; the account names are the AccountPrefix plus a
  number and their e-mail ends in `@bugsquad.invalid`); (3) back up the characters database; (4) delete exactly those characters
  with the core's character deletion (or by hand in the characters tables), then delete their `squad_seat` rows from
  `playerbots_random_bots` (`DELETE FROM playerbots_random_bots WHERE bot IN (...) AND event = 'squad_seat'`); (5) start the
  worldserver: the missing slots are made again. Fix later: a tool that lists and deletes them.
- **Worgen and goblin start areas.** Location: `RandomPlayerbotFactory::CreateBotCharacter`. The characters are made at level 1 in
  their phased start areas and moved on by the first placement; the phase left over from the start quest chain is not cleared.
  Fix: check the first live start, then clear the start-area phase aura on placement if bots stay phased.
- **Placement and login are not in the unit tests.** Location: `RandomPlayerbotMgr::SelectBugSquad`, `DropRandomSurplus`,
  `LoginBugSquad`. The budget arithmetic, the seat matching and the placement decision (Eastern Kingdoms, map 0) are pure
  and tested; the manager methods that apply them need a live start with the squad on and off, restarts in both directions and a
  full random pool. Fix: run those four cases on the test realm.
