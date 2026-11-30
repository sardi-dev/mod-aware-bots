#pragma once
#include <string>
class Player;
class Unit;
namespace Outland70
{
bool Casting(Unit* unit, unsigned id);
bool Protected(Unit* unit);
Unit* Target(Player* bot, std::string const& name);
bool Active(Player* bot, std::string const& name);
}
