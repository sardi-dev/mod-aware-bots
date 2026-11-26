#ifndef PLAYERBOT_RIDING_POLICY_H
#define PLAYERBOT_RIDING_POLICY_H

#include <algorithm>
#include <cstdint>
#include <vector>

namespace RidingPolicy
{
struct RidingGates
{
    std::uint32_t ground, fastGround, flying, fastFlying;
};

enum RidingSpell : std::uint32_t
{
    Apprentice = 33388, Journeyman = 33391, Expert = 34090, FlightMastersLicense = 90267,
    ColdWeatherFlying = 54197, Artisan = 34091, Master = 90265, FourWinds = 115913
};

static const std::vector<std::uint32_t> humanGround = {470, 6648, 458, 472};
static const std::vector<std::uint32_t> humanFastGround = {23228, 23227, 23229};
static const std::vector<std::uint32_t> orcGround = {6654, 6653, 580};
static const std::vector<std::uint32_t> orcFastGround = {23250, 23252, 23251};
static const std::vector<std::uint32_t> dwarfGround = {6899, 6777, 6898};
static const std::vector<std::uint32_t> dwarfFastGround = {23238, 23239, 23240};
static const std::vector<std::uint32_t> nightElfGround = {10789, 8394, 10793};
static const std::vector<std::uint32_t> nightElfFastGround = {23219, 23220, 63637};
static const std::vector<std::uint32_t> undeadGround = {17463, 17464, 17462};
static const std::vector<std::uint32_t> undeadFastGround = {17465, 23246, 66846};
static const std::vector<std::uint32_t> taurenGround = {18990, 18989, 64657};
static const std::vector<std::uint32_t> taurenFastGround = {23249, 23248, 23247};
static const std::vector<std::uint32_t> gnomeGround = {10969, 17453, 10873, 17454};
static const std::vector<std::uint32_t> gnomeFastGround = {23225, 23223, 23222};
static const std::vector<std::uint32_t> trollGround = {10796, 10799, 8395};
static const std::vector<std::uint32_t> trollFastGround = {23241, 23242, 23243};
static const std::vector<std::uint32_t> draeneiGround = {34406, 35711, 35710};
static const std::vector<std::uint32_t> draeneiFastGround = {35713, 35712, 35714};
static const std::vector<std::uint32_t> bloodElfGround = {33660, 35020, 35022, 35018};
static const std::vector<std::uint32_t> bloodElfFastGround = {35025, 35025, 35027};
static const std::vector<std::uint32_t> allianceFlying = {32235, 32239, 32240};
static const std::vector<std::uint32_t> allianceFastFlying = {32242, 32289, 32290, 32292};
static const std::vector<std::uint32_t> hordeFlying = {32244, 32245, 32243};
static const std::vector<std::uint32_t> hordeFastFlying = {32295, 32297, 32246, 32296};

inline bool RidingSpellAboveLevel(std::uint32_t spell, std::uint32_t level, RidingGates const& gates)
{
    struct Tier { std::uint32_t spell, level; };
    Tier const riding[] = {{Apprentice, gates.ground}, {Journeyman, gates.fastGround},
        {Expert, gates.flying}, {FlightMastersLicense, gates.flying}, {ColdWeatherFlying, gates.flying},
        {Artisan, gates.fastFlying}, {Master, 80}, {FourWinds, 90}};
    for (auto const& tier : riding)
        if (tier.spell == spell)
            return level < tier.level;

    struct MountTier { std::vector<std::uint32_t> const* spells; std::uint32_t level; };
    MountTier const mounts[] = {
        {&humanGround, gates.ground},
        {&humanFastGround, gates.fastGround},
        {&orcGround, gates.ground},
        {&orcFastGround, gates.fastGround},
        {&dwarfGround, gates.ground},
        {&dwarfFastGround, gates.fastGround},
        {&nightElfGround, gates.ground},
        {&nightElfFastGround, gates.fastGround},
        {&undeadGround, gates.ground},
        {&undeadFastGround, gates.fastGround},
        {&taurenGround, gates.ground},
        {&taurenFastGround, gates.fastGround},
        {&gnomeGround, gates.ground},
        {&gnomeFastGround, gates.fastGround},
        {&trollGround, gates.ground},
        {&trollFastGround, gates.fastGround},
        {&draeneiGround, gates.ground},
        {&draeneiFastGround, gates.fastGround},
        {&bloodElfGround, gates.ground},
        {&bloodElfFastGround, gates.fastGround},
        {&allianceFlying, gates.flying},
        {&allianceFastFlying, gates.fastFlying},
        {&hordeFlying, gates.flying},
        {&hordeFastFlying, gates.fastFlying},
    };
    for (auto const& tier : mounts)
        if (std::find(tier.spells->begin(), tier.spells->end(), spell) != tier.spells->end())
            return level < tier.level;
    return false;
}

inline std::uint32_t MaximumRidingSkill(std::uint32_t level, RidingGates const& gates)
{
    std::uint32_t skill = 0;
    if (level >= gates.ground) skill = 75;
    if (level >= gates.fastGround) skill = 150;
    if (level >= gates.flying) skill = 225;
    if (level >= gates.fastFlying) skill = 300;
    if (level >= 80) skill = 375;
    return skill;
}
}
#endif
