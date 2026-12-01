/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "CraftTriggers.h"

#include "BotCrafting.h"
#include "BotDisenchant.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"

bool CraftableUpgradeTrigger::IsActive()
{
    // A player crafts between fights; so does an alt, and never while its master fights.
    if (!BotCrafting::Enabled() || !bot->IsAlive() || bot->IsInCombat() || bot->isMoving())
        return false;

    Player* master = botAI->GetMaster();
    if (master && master != bot && master->IsInCombat())
        return false;

    return BotCrafting::FindCraftableUpgrade(botAI, bot) != 0;
}

bool CraftableSkillTrigger::IsActive()
{
    // Only on a visit the errand opened (BotCrafting::OnVisitStart), between fights and standing still, never in a group
    // or while a cast is under way.
    if (!BotCrafting::SkillEnabled() || !bot->IsAlive() || bot->IsInCombat() || bot->isMoving() || bot->GetGroup() ||
        bot->IsNonMeleeSpellCasted(false))
        return false;

    return BotCrafting::VisitWorking(bot) && BotCrafting::FindSkillCraft(botAI, bot) != 0;
}

bool DisenchantJunkTrigger::IsActive()
{
    if (!BotDisenchant::Enabled() || !bot->IsAlive())
        return false;

    // Open loot of a disenchanted item is taken whatever else happens; the cast itself only between fights, standing still.
    if (BotDisenchant::LootOpen(bot))
        return true;

    if (bot->IsInCombat() || bot->isMoving() || bot->GetGroup() || bot->GetMap()->Instanceable() || bot->IsNonMeleeSpellCasted(false))
        return false;

    return BotDisenchant::FindCandidate(botAI, bot) != nullptr;
}
