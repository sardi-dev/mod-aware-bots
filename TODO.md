# Known issues and tech debt

## Bug Squad (2026-12-09)

- **Only syntax-checked in the module clone.** Location: `src/Manager/BugSquad.cpp`, the guard sites and the wiring in
  `RandomPlayerbotMgr.cpp`. The pure roster policy has unit tests and every changed file passes the syntax check against the
  core headers, but the first server build and the first start with `AiPlayerbot.BugSquad.Enable = 1` are still to be read.
- **Stranded characters fill their account.** Location: `BugSquad::CreateCharacters`. Squad characters are matched to roster
  slots by the seat saved when they were made and only while they still fit the slot (class and race). After a change of sizes
  or of `AiPlayerbot.BugSquad.Faction.*` the characters that no longer fit are left alone and logged, and a new character is made
  for the slot, but only while its account (ten characters) has room. Fix: delete the stranded characters by hand, or add a tool
  that does it.
- **Worgen and goblin start areas.** Location: `RandomPlayerbotFactory::CreateBotCharacter`. The characters are made at level 1 in
  their phased start areas and moved on by the first placement; the phase left over from the start quest chain is not cleared.
  Fix: check the first live start, then clear the start-area phase aura on placement if bots stay phased.
- **Placement and login are not in the unit tests.** Location: `RandomPlayerbotMgr::SelectBugSquad`, `DropRandomSurplus`,
  `LoginBugSquad`. The budget arithmetic, the seat matching and the placement decision (Eastern Kingdoms, map 0) are pure
  and tested; the manager methods that apply them need a live start with the squad on and off, a reload in both directions and a
  full random pool. Fix: run those four cases on the test realm.
