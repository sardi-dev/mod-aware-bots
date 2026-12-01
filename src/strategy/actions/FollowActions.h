#ifndef _PLAYERBOT_FOLLOWACTIONS_H
#define _PLAYERBOT_FOLLOWACTIONS_H

#include "FollowFallbackPolicy.h"
#include "MovementActions.h"

class PlayerbotAI;

class FollowAction : public MovementAction
{
public:
    FollowAction(PlayerbotAI* botAI, std::string const name = "follow") : MovementAction(botAI, name) {}

    bool Execute(Event event) override;
    bool isUseful() override;
    bool CanDeadFollow(Unit* target);

private:
    // The second try at the leader's own spot (FollowFallbackPolicy.h).
    FollowFallbackPolicy::State fallback;
};

class FleeToMasterAction : public FollowAction
{
public:
    FleeToMasterAction(PlayerbotAI* botAI) : FollowAction(botAI, "flee to master") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

#endif
