/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * The gear errand (AiPlayerbot.GearErrand.Enable): a random bot with 3 or more empty or very poor equipment slots goes to a
 * vendor of the town (or hub) it stands in that sells an upgrade it can pay for with its own gear budget, in the style of
 * the other town errands (Utils/ErrandPolicy.h, Errand::Gear). Rules: Utils/GearGapPolicy.h. Nothing is handed out: the
 * money is the bot's, the vendor's price is the vendor's.
 */

#ifndef MOD_AWARE_BOTS_GEARERRAND_H
#define MOD_AWARE_BOTS_GEARERRAND_H

#include "Define.h"

#include <vector>

class Creature;
class Player;
class PlayerbotAI;

namespace GearErrand
{
    bool Enabled();

    // The bot has the gaps and is not in its cooldown after a visit: a reason to draw the town errands more often.
    bool Wanted(Player* bot);

    // The nearest of the first few `vendors` that sells the bot an upgrade, or nullptr. The vendor lists are read at most
    // every GearGapPolicy::SCAN_COOLDOWN_MS per bot; the answer holds for that long while the vendor stays in `vendors`.
    Creature* FindVendor(PlayerbotAI* botAI, Player* bot, std::vector<Creature*> const& vendors);

    // The bot picked the errand.
    void OnStart(Player* bot, Creature* vendor);

    // The bot stands at the vendor: it buys what it can and the visit's cooldown starts.
    void OnArrival(PlayerbotAI* botAI, Player* bot, Creature* vendor);
}

#endif
