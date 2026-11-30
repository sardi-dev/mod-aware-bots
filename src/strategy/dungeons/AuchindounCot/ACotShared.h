#pragma once
#include <string>
class Player;
class Unit;
namespace ACot
{
constexpr unsigned SONIC_BOOM = 33923;
constexpr unsigned VORPIL = 18732, TRAVELER = 19226, CHAOS = 33684, RAIN = 33617;
constexpr unsigned THRALL = 17876, DRAKE = 17848, WHIRLWIND = 31909;
constexpr unsigned SKARLOC = 17862, HOLY_LIGHT = 29427, EPOCH = 18096, BREATH = 31914;
bool Casting(Unit* unit, unsigned spell);
bool Protected(Unit* unit);
Unit* EscortAttacker(Player* bot);
Unit* SonicCaster(Player* bot);
bool Active(Player* bot, std::string const& name);
}
