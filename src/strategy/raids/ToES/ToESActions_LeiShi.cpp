/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

// Lei Shi (boss_lei_shi.cpp): Get Away! pushes the raid back, Hide takes her out of sight, and at 80, 60, 40 and 20
// percent Protect calls the Animated Protectors.

#include "ToESActions.h"

#include "PlayerbotAI.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ToESShared.h"

using namespace ToESPolicy;

namespace
{
// The radius of an area spell centred on its caster, from its widest area effect
float AreaRadius(SpellInfo const* info, Player* bot)
{
    float radius = 0.0f;
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        if (info->Effects[i].IsEffect() && info->Effects[i].IsTargetingArea())
            radius = std::max(radius, info->Effects[i].CalcRadius(bot));
    return radius > 0.0f ? radius : 8.0f;
}
}  // namespace

// The push of Get Away! moves a member back a few yards a second; walking forward is what the encounter asks for, and
// what halves the damage of the channel's hits (spell_get_away_dmg).
bool ToESGetAwayAction::Execute(Event /*event*/)
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.leiShi)
        return false;

    float const stand = PlayerBotSpec::IsMelee(bot) ? GET_AWAY_MELEE_STAND : GET_AWAY_RANGED_STAND;
    return MoveTo(scene.leiShi, stand - 1.0f, MovementPriority::MOVEMENT_FORCED);
}

bool ToESHideSpreadAction::Execute(Event /*event*/)
{
    return MoveFromGroup(HIDE_SPREAD_DISTANCE);
}

// A spell aimed at the ground goes to her spot; one centred on the caster is cast once the bot stands inside its
// radius. Only a bot within clue range gets here, so no member walks to her from afar.
bool ToESHideAreaAction::Execute(Event /*event*/)
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.leiShi)
        return false;

    float const x = scene.leiShi->GetPositionX();
    float const y = scene.leiShi->GetPositionY();
    float const z = scene.leiShi->GetPositionZ();

    for (uint32 i = 0; i < ToES::AREA_SPELL_NAME_COUNT; ++i)
    {
        uint32 const spellId = AI_VALUE2(uint32, "spell id", ToES::AREA_SPELL_NAMES[i]);
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info || info->IsPositive() || !info->IsTargetingArea())
            continue;

        if (info->Targets & TARGET_FLAG_DEST_LOCATION)
        {
            if (botAI->CanCastSpell(spellId, x, y, z, 0))
                return botAI->CastSpell(spellId, x, y, z);
            continue;
        }

        if (!botAI->CanCastSpell(spellId, bot))
            continue;

        if (bot->GetExactDist2d(scene.leiShi) > AreaRadius(info, bot) - 1.0f)
            return MoveTo(MAP_ID, x, y, z, false, false, false, false, MovementPriority::MOVEMENT_COMBAT);

        return botAI->CastSpell(spellId, bot);
    }
    return false;
}

bool ToESProtectDpsAction::Execute(Event /*event*/)
{
    Unit* protector = ToES::WantedAnimatedProtector(ToES::Scan(botAI), bot);
    return protector && Attack(protector);
}

bool ToESProtectTankAction::Execute(Event /*event*/)
{
    ToES::Scene const& scene = ToES::Scan(botAI);
    if (!scene.leiShi)
        return false;

    unsigned const number = ProtectNumber(scene.leiShi->GetHealthPct());
    bool const mainTank = PlayerBotSpec::IsMainTank(bot);

    if (TankOnProtectors(mainTank, number))
    {
        Unit* loose = ToES::ProtectorLoose(scene, bot);
        if (!loose)
            return false;

        // A taunt only when somebody else holds it
        if (loose->GetVictim() && ToES::Taunt(botAI, loose))
            return true;
        return Attack(loose);
    }

    if (TankOnLeiShi(mainTank, number) && scene.leiShi->GetVictim() != bot)
        return ToES::Taunt(botAI, scene.leiShi) || Attack(scene.leiShi);

    return false;
}
