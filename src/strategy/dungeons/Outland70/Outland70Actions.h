#pragma once
#include "AttackActions.h"
#include "MovementActions.h"
class Outland70Attack : public AttackAction
{
public:
    Outland70Attack(PlayerbotAI* ai, std::string const& name) : AttackAction(ai, name) {}
    bool Execute(Event event) override;
};
class Outland70Move : public MovementAction
{
public:
    Outland70Move(PlayerbotAI* ai, std::string const& name) : MovementAction(ai, name) {}
    bool Execute(Event event) override;
};
class Outland70Stop : public Action
{
public:
    Outland70Stop(PlayerbotAI* ai) : Action(ai, "o70 stop") {}
    bool Execute(Event event) override;
};
class Outland70Interrupt : public Action
{
public:
    Outland70Interrupt(PlayerbotAI* ai) : Action(ai, "o70 interrupt") {}
    bool Execute(Event event) override;
};
