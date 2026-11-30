#include "Outland70Shared.h"
#include "TbcOutland70Policy.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "EncounterHelpers.h"
#include "Spell.h"
#include <list>

bool Outland70::Casting(Unit* unit, unsigned id)
{
    if (!unit)
        return false;
    for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
    {
        Spell* spell = unit->GetCurrentSpell(CurrentSpellTypes(slot));
        if (spell && spell->m_spellInfo && spell->m_spellInfo->Id == id)
            return true;
    }
    return false;
}
bool Outland70::Protected(Unit* unit)
{
    return unit && TbcOutland70Policy::ProtectMedivh(unit->GetMapId(), unit->GetEntry());
}
Unit* Outland70::Target(Player* bot, std::string const& name)
{
    if (name == "o70 escort")
    {
        Unit* medivh = bot->FindNearestCreature(15608, 100.0f, true);
        if (medivh)
        {
            unsigned const entries[] = {17835, 21818, 17892, 18994, 18995};
            for (unsigned entry : entries)
            {
                std::list<Creature*> found;
                bot->GetCreatureListWithEntryInGrid(found, entry, 100.0f);
                for (Creature* add : found)
                {
                    if (!add || !add->IsAlive() || !bot->IsValidAttackTarget(add))
                        continue;
                    bool corrupting = false;
                    for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
                    {
                        Spell* spell = add->GetCurrentSpell(CurrentSpellTypes(slot));
                        if (spell && spell->m_spellInfo && spell->m_spellInfo->Id == 31326 && spell->m_targets.GetUnitTarget() == medivh)
                            corrupting = true;
                    }
                    if (TbcOutland70Policy::EscortThreat(add->GetVictim() == medivh, corrupting, add->GetDistance(medivh)))
                        return add;
                }
            }
        }
        return nullptr;
    }
    unsigned const shattered[] = {17621, 17622, 17623, 17695};
    unsigned const steam[] = {17954, 17951};
    unsigned const botanica[] = {19953, 19949, 20083, 20078};
    unsigned const arcatraz[] = {21466, 21467};
    unsigned const* entries = nullptr;
    unsigned count = 0;
    if (name == "o70 shattered")
    {
        entries = shattered;
        count = 4;
    }
    if (name == "o70 steam")
    {
        entries = steam;
        count = 2;
    }
    if (name == "o70 botanica")
    {
        entries = botanica;
        count = 4;
    }
    if (name == "o70 arcatraz")
    {
        entries = arcatraz;
        count = 2;
    }
    for (unsigned i = 0; i < count; ++i)
    {
        std::list<Creature*> found;
        bot->GetCreatureListWithEntryInGrid(found, entries[i], 80.0f);
        for (Creature* add : found)
        {
            if (!add || !add->IsAlive() || !bot->IsValidAttackTarget(add))
                continue;
            unsigned bossEntry = TbcOutland70Policy::BossForAdd(entries[i]);
            Unit* boss = bot->FindNearestCreature(bossEntry, 100.0f, true);
            if (TbcOutland70Policy::EligibleAdd(entries[i], add->HasAura(31543), boss && boss->IsInCombat()))
                return add;
        }
    }
    return nullptr;
}
bool Outland70::Active(Player* bot, std::string const& name)
{
    using namespace TbcOutland70Policy;
    if (name == "o70 shattered" || name == "o70 steam" || name == "o70 botanica" || name == "o70 arcatraz" || name == "o70 escort")
    {
        Unit* target = Target(bot, name);
        return FocusAdd(PlayerBotSpec::IsDps(bot), PlayerBotSpec::IsTank(bot), true, target != nullptr, bot->GetVictim() == target);
    }
    if (name == "o70 dance")
    {
        Unit* boss = bot->FindNearestCreature(16808, 100.0f, true);
        return Spread(boss && (Casting(boss, 30739) || boss->HasAura(30739)), PlayerBotSpec::IsTank(bot),
            EncounterHelpers::GetNearestPlayerInRadius(bot, 10.0f) != nullptr);
    }
    if (name == "o70 whirlwind")
    {
        Unit* boss = bot->FindNearestCreature(20885, 80.0f, true);
        return boss && Retreat(Casting(boss, 36142) || boss->HasAura(36142), PlayerBotSpec::IsMelee(bot) && !PlayerBotSpec::IsTank(bot), bot->GetDistance2d(boss), 10.0f);
    }
    if (name == "o70 interrupt")
    {
        Unit* boss = bot->FindNearestCreature(20912, 80.0f, true);
        return InterruptMindRend(Casting(boss, 36924) || Casting(boss, 39017));
    }
    if (name == "o70 stop")
    {
        if (Protected(bot->GetVictim()))
            return true;
        for (uint8 slot = CURRENT_FIRST_NON_MELEE_SPELL; slot < CURRENT_MAX_SPELL; ++slot)
        {
            Spell* spell = bot->GetCurrentSpell(CurrentSpellTypes(slot));
            if (spell && spell->m_spellInfo && !spell->m_spellInfo->IsPositive() && Protected(spell->m_targets.GetUnitTarget()))
                return true;
        }
    }
    return false;
}
