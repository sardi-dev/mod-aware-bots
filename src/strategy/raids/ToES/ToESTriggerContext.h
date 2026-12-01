/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef PLAYERBOTS_TOESTRIGGERCONTEXT_H
#define PLAYERBOTS_TOESTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "ToESTriggers.h"

class RaidToESTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidToESTriggerContext()
    {
        creators["toes protector order"] = &RaidToESTriggerContext::protector_order;
        creators["toes corrupted waters"] = &RaidToESTriggerContext::corrupted_waters;
        creators["toes waters stand"] = &RaidToESTriggerContext::waters_stand;
        creators["toes cleansing waters"] = &RaidToESTriggerContext::cleansing_waters;
        creators["toes lightning prison"] = &RaidToESTriggerContext::lightning_prison;
        creators["toes defiled ground"] = &RaidToESTriggerContext::defiled_ground;

        creators["toes sunbeam enter"] = &RaidToESTriggerContext::sunbeam_enter;
        creators["toes sunbeam leave"] = &RaidToESTriggerContext::sunbeam_leave;
        creators["toes unstable sha"] = &RaidToESTriggerContext::unstable_sha;
        creators["toes terror kill"] = &RaidToESTriggerContext::terror_kill;
        creators["toes terror tank"] = &RaidToESTriggerContext::terror_tank;
        creators["toes day stand"] = &RaidToESTriggerContext::day_stand;
        creators["toes day heal"] = &RaidToESTriggerContext::day_heal;

        creators["toes get away"] = &RaidToESTriggerContext::get_away;
        creators["toes hide spread"] = &RaidToESTriggerContext::hide_spread;
        creators["toes hide area"] = &RaidToESTriggerContext::hide_area;
        creators["toes protect dps"] = &RaidToESTriggerContext::protect_dps;
        creators["toes protect tank"] = &RaidToESTriggerContext::protect_tank;

        creators["toes breath wall"] = &RaidToESTriggerContext::breath_wall;
        creators["toes light keeper"] = &RaidToESTriggerContext::light_keeper;
        creators["toes shrine bowman"] = &RaidToESTriggerContext::shrine_bowman;
        creators["toes shrine return"] = &RaidToESTriggerContext::shrine_return;
        creators["toes thrash"] = &RaidToESTriggerContext::thrash;
    }

private:
    static Trigger* protector_order(PlayerbotAI* botAI)
    {
        return new ToESProtectorOrderTrigger(botAI);
    }

    static Trigger* corrupted_waters(PlayerbotAI* botAI)
    {
        return new ToESCorruptedWatersTrigger(botAI);
    }

    static Trigger* waters_stand(PlayerbotAI* botAI)
    {
        return new ToESWatersStandTrigger(botAI);
    }

    static Trigger* cleansing_waters(PlayerbotAI* botAI)
    {
        return new ToESCleansingWatersTrigger(botAI);
    }

    static Trigger* lightning_prison(PlayerbotAI* botAI)
    {
        return new ToESLightningPrisonTrigger(botAI);
    }

    static Trigger* defiled_ground(PlayerbotAI* botAI)
    {
        return new ToESDefiledGroundTrigger(botAI);
    }

    static Trigger* sunbeam_enter(PlayerbotAI* botAI)
    {
        return new ToESSunbeamEnterTrigger(botAI);
    }

    static Trigger* sunbeam_leave(PlayerbotAI* botAI)
    {
        return new ToESSunbeamLeaveTrigger(botAI);
    }

    static Trigger* unstable_sha(PlayerbotAI* botAI)
    {
        return new ToESUnstableShaTrigger(botAI);
    }

    static Trigger* terror_kill(PlayerbotAI* botAI)
    {
        return new ToESTerrorKillTrigger(botAI);
    }

    static Trigger* terror_tank(PlayerbotAI* botAI)
    {
        return new ToESTerrorTankTrigger(botAI);
    }

    static Trigger* day_stand(PlayerbotAI* botAI)
    {
        return new ToESDayStandTrigger(botAI);
    }

    static Trigger* day_heal(PlayerbotAI* botAI)
    {
        return new ToESDayHealTrigger(botAI);
    }

    static Trigger* get_away(PlayerbotAI* botAI)
    {
        return new ToESGetAwayTrigger(botAI);
    }

    static Trigger* hide_spread(PlayerbotAI* botAI)
    {
        return new ToESHideSpreadTrigger(botAI);
    }

    static Trigger* hide_area(PlayerbotAI* botAI)
    {
        return new ToESHideAreaTrigger(botAI);
    }

    static Trigger* protect_dps(PlayerbotAI* botAI)
    {
        return new ToESProtectDpsTrigger(botAI);
    }

    static Trigger* protect_tank(PlayerbotAI* botAI)
    {
        return new ToESProtectTankTrigger(botAI);
    }

    static Trigger* breath_wall(PlayerbotAI* botAI)
    {
        return new ToESBreathWallTrigger(botAI);
    }

    static Trigger* light_keeper(PlayerbotAI* botAI)
    {
        return new ToESLightKeeperTrigger(botAI);
    }

    static Trigger* shrine_bowman(PlayerbotAI* botAI)
    {
        return new ToESShrineBowmanTrigger(botAI);
    }

    static Trigger* shrine_return(PlayerbotAI* botAI)
    {
        return new ToESShrineReturnTrigger(botAI);
    }

    static Trigger* thrash(PlayerbotAI* botAI)
    {
        return new ToESThrashTrigger(botAI);
    }
};

#endif
