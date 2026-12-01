/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef PLAYERBOTS_TOESACTIONCONTEXT_H
#define PLAYERBOTS_TOESACTIONCONTEXT_H

#include "Action.h"
#include "NamedObjectContext.h"
#include "ToESActions.h"

class RaidToESActionContext : public NamedObjectContext<Action>
{
public:
    RaidToESActionContext()
    {
        creators["toes protector order"] = &RaidToESActionContext::protector_order;
        creators["toes corrupted waters"] = &RaidToESActionContext::corrupted_waters;
        creators["toes waters stand"] = &RaidToESActionContext::waters_stand;
        creators["toes cleansing waters"] = &RaidToESActionContext::cleansing_waters;
        creators["toes lightning prison"] = &RaidToESActionContext::lightning_prison;
        creators["toes defiled ground"] = &RaidToESActionContext::defiled_ground;

        creators["toes sunbeam enter"] = &RaidToESActionContext::sunbeam_enter;
        creators["toes sunbeam leave"] = &RaidToESActionContext::sunbeam_leave;
        creators["toes unstable sha"] = &RaidToESActionContext::unstable_sha;
        creators["toes terror kill"] = &RaidToESActionContext::terror_kill;
        creators["toes terror tank"] = &RaidToESActionContext::terror_tank;
        creators["toes day stand"] = &RaidToESActionContext::day_stand;
        creators["toes day heal"] = &RaidToESActionContext::day_heal;

        creators["toes get away"] = &RaidToESActionContext::get_away;
        creators["toes hide spread"] = &RaidToESActionContext::hide_spread;
        creators["toes hide area"] = &RaidToESActionContext::hide_area;
        creators["toes protect dps"] = &RaidToESActionContext::protect_dps;
        creators["toes protect tank"] = &RaidToESActionContext::protect_tank;

        creators["toes breath wall"] = &RaidToESActionContext::breath_wall;
        creators["toes light keeper"] = &RaidToESActionContext::light_keeper;
        creators["toes shrine bowman"] = &RaidToESActionContext::shrine_bowman;
        creators["toes shrine return"] = &RaidToESActionContext::shrine_return;
        creators["toes thrash"] = &RaidToESActionContext::thrash;
    }

private:
    static Action* protector_order(PlayerbotAI* botAI)
    {
        return new ToESProtectorOrderAction(botAI);
    }

    static Action* corrupted_waters(PlayerbotAI* botAI)
    {
        return new ToESCorruptedWatersAction(botAI);
    }

    static Action* waters_stand(PlayerbotAI* botAI)
    {
        return new ToESWatersStandAction(botAI);
    }

    static Action* cleansing_waters(PlayerbotAI* botAI)
    {
        return new ToESCleansingWatersAction(botAI);
    }

    static Action* lightning_prison(PlayerbotAI* botAI)
    {
        return new ToESLightningPrisonAction(botAI);
    }

    static Action* defiled_ground(PlayerbotAI* botAI)
    {
        return new ToESDefiledGroundAction(botAI);
    }

    static Action* sunbeam_enter(PlayerbotAI* botAI)
    {
        return new ToESSunbeamEnterAction(botAI);
    }

    static Action* sunbeam_leave(PlayerbotAI* botAI)
    {
        return new ToESSunbeamLeaveAction(botAI);
    }

    static Action* unstable_sha(PlayerbotAI* botAI)
    {
        return new ToESUnstableShaAction(botAI);
    }

    static Action* terror_kill(PlayerbotAI* botAI)
    {
        return new ToESTerrorKillAction(botAI);
    }

    static Action* terror_tank(PlayerbotAI* botAI)
    {
        return new ToESTerrorTankAction(botAI);
    }

    static Action* day_stand(PlayerbotAI* botAI)
    {
        return new ToESDayStandAction(botAI);
    }

    static Action* day_heal(PlayerbotAI* botAI)
    {
        return new ToESDayHealAction(botAI);
    }

    static Action* get_away(PlayerbotAI* botAI)
    {
        return new ToESGetAwayAction(botAI);
    }

    static Action* hide_spread(PlayerbotAI* botAI)
    {
        return new ToESHideSpreadAction(botAI);
    }

    static Action* hide_area(PlayerbotAI* botAI)
    {
        return new ToESHideAreaAction(botAI);
    }

    static Action* protect_dps(PlayerbotAI* botAI)
    {
        return new ToESProtectDpsAction(botAI);
    }

    static Action* protect_tank(PlayerbotAI* botAI)
    {
        return new ToESProtectTankAction(botAI);
    }

    static Action* breath_wall(PlayerbotAI* botAI)
    {
        return new ToESBreathWallAction(botAI);
    }

    static Action* light_keeper(PlayerbotAI* botAI)
    {
        return new ToESLightKeeperAction(botAI);
    }

    static Action* shrine_bowman(PlayerbotAI* botAI)
    {
        return new ToESShrineBowmanAction(botAI);
    }

    static Action* shrine_return(PlayerbotAI* botAI)
    {
        return new ToESShrineReturnAction(botAI);
    }

    static Action* thrash(PlayerbotAI* botAI)
    {
        return new ToESThrashAction(botAI);
    }
};

#endif
