#pragma once

class Player;
class Unit;

namespace BFShared
{
constexpr unsigned MAP_ID = 542;
constexpr unsigned POISON_CLOUD = 17662;
constexpr unsigned POISON = 30914;
float CloudRadius();
Unit* NearbyCloud(Player* bot);
constexpr unsigned BROGGOK = 17380;
constexpr unsigned DOMINATION = 30923;
constexpr unsigned KELIDAN = 17377;
constexpr unsigned BURNING_NOVA = 30940;
}
