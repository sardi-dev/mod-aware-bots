/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Alt bots craft their gear upgrades like a player (design decision 0021): when a recipe the bot knows makes an
 * upgrade for its spec and it carries the reagents and stands where the recipe can be made (anvil, forge, tools), it
 * crafts it; the item push then equips it. Nothing is handed out; the reagents are its own.
 *
 * BT-776 (ADR 0016 and 0017): a random bot also crafts to raise its crafting and secondary skills, like a player who
 * makes what he can from the goods he carries. In town it runs a crafting visit (ErrandPolicy::Errand::Craft) to the
 * station its recipe needs (cooking fire, anvil, forge) or to the inn, makes things while a recipe still gives a skill
 * point, and leaves. The core takes the reagents and gives the skill point (Player::UpdateCraftSkill); nothing else
 * writes a skill. The rules are in SkillCraftPolicy.h.
 */

#ifndef MOD_AWARE_BOTS_BOTCRAFTING_H
#define MOD_AWARE_BOTS_BOTCRAFTING_H

#include "Action.h"
#include "Define.h"

#include <vector>

class Player;
class PlayerbotAI;

namespace BotCrafting
{
    // AiPlayerbot.AltBotsCraftGear (default 1).
    bool Enabled();

    // A known recipe that makes a gear upgrade for the bot's spec and can be cast right here, or 0.
    // The answer is kept for a while per bot, since checking every recipe is expensive.
    uint32 FindCraftableUpgrade(PlayerbotAI* botAI, Player* bot);

    // Forget the kept answer, after crafting.
    void Forget(Player* bot);

    // AiPlayerbot.RandomBotsCraftForSkill (default 0).
    bool SkillEnabled();

    // BT-776: whether this random bot should visit a crafting spot now: the switch is on, its last visit is long
    // enough ago, the bags have room, and a recipe it knows still gives it a skill point from the reagents it carries.
    // `foci` are the stations its recipes need (SpellFocusObject ids, 0 for a recipe that needs none), the surest skill
    // point first, so a town without the first station can still offer the next. Kept per bot for a minute.
    bool SkillVisitWanted(PlayerbotAI* botAI, Player* bot, std::vector<uint32>& foci);

    // The bot picked the visit as its errand; it may not pick it again for a few minutes if it never arrives.
    void OnVisitChosen(Player* bot);

    // BT-811: a crafting visit has no station or corner in reach, so the bot may walk to a town (the nearest innkeeper on its
    // map) for it: due when the switch is on, a recipe could be made, and the last such walk is long enough ago.
    bool HubTripDue(PlayerbotAI* botAI, Player* bot);
    bool FindFarHub(Player* bot, uint32& mapId, float& x, float& y, float& z, uint32& entry);
    void NoteHubTrip(Player* bot);

    // The visit begins when the bot reaches its spot and ends with the errand.
    void OnVisitStart(Player* bot);
    void OnVisitEnd(Player* bot);

    // The visit is still making things (a cast within the last seconds, inside the bounds of SkillCraftPolicy).
    bool VisitWorking(Player* bot);

    // A recipe to make right here, right now (the stations within reach count), or 0. Kept for a moment per bot so the
    // trigger and the action ask the core once.
    uint32 FindSkillCraft(PlayerbotAI* botAI, Player* bot);

    // The cast went out (or did not); counts toward the visit's bounds.
    void NoteSkillCast(Player* bot, uint32 spellId, bool started);
}

class CraftUpgradeAction : public Action
{
public:
    CraftUpgradeAction(PlayerbotAI* botAI) : Action(botAI, "craft upgrade") {}

    bool Execute(Event event) override;
};

// BT-776: a random bot makes a thing it knows, from what it carries, to raise a skill.
class CraftForSkillAction : public Action
{
public:
    CraftForSkillAction(PlayerbotAI* botAI) : Action(botAI, "craft for skill") {}

    bool Execute(Event event) override;
};

#endif
