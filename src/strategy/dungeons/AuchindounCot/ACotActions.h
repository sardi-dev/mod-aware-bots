#pragma once
#include "AttackActions.h"
#include "MovementActions.h"

class ACotMoveAction : public MovementAction
{
public:
    ACotMoveAction(PlayerbotAI* ai, std::string const& name) : MovementAction(ai, name) {}
    bool Execute(Event event) override;
};
class ACotAttackAction : public AttackAction
{
public:
    ACotAttackAction(PlayerbotAI* ai, std::string const& name) : AttackAction(ai, name) {}
    bool Execute(Event event) override;
};
class ACotStopAction : public Action
{
public:
    ACotStopAction(PlayerbotAI* ai) : Action(ai, "acot stop") {}
    bool Execute(Event event) override;
};
class ACotInterruptAction : public Action
{
public:
    ACotInterruptAction(PlayerbotAI* ai) : Action(ai, "oh interrupt") {}
    bool Execute(Event event) override;
};
