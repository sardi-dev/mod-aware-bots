/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

#ifndef _PLAYERBOT_RANDOMPLAYERBOTFACTORY_H
#define _PLAYERBOT_RANDOMPLAYERBOTFACTORY_H

#include <map>
#include <unordered_map>
#include <vector>

#include "Common.h"
#include "DBCEnums.h"
#include "SharedDefines.h"

class Player;
class WorldSession;

class RandomPlayerbotFactory
{
public:
    // AC Bot/Factory/RandomPlayerbotFactory.h:26-47 - playerbots_names.gender is this race+gender code (#627)
    enum class NameRaceAndGender : uint8
    {
        // Generic is the category used for human & undead
        GenericMale = 0,
        GenericFemale,
        GnomeMale,
        GnomeFemale,
        DwarfMale,
        DwarfFemale,
        NightelfMale,
        NightelfFemale,
        DraeneiMale,
        DraeneiFemale,
        OrcMale,
        OrcFemale,
        TrollMale,
        TrollFemale,
        TaurenMale,
        TaurenFemale,
        BloodelfMale,
        BloodelfFemale
    };

    static constexpr NameRaceAndGender CombineRaceAndGender(uint8 race, uint8 gender);

    RandomPlayerbotFactory(uint32 accountId);
    virtual ~RandomPlayerbotFactory() {}

    // Returns the new character's low GUID, 0 on failure. faction: -1 picks a random side, 0 Horde, 1 Alliance (the
    // higher batch sets it so its sides stay balanced).
    uint32 CreateRandomBot(WorldSession* session, Classes cls, std::unordered_map<NameRaceAndGender, std::vector<std::string>>& names,
        int8 faction = -1);
    // The character of a race, gender and name chosen by the caller, with a look a player could pick; returns its low GUID, 0 on
    // failure. CreateRandomBot ends here.
    uint32 CreateBotCharacter(WorldSession* session, Classes cls, uint8 race, uint8 gender, std::string const& name);
    static void CreateRandomBots();
    // #611 item 4: AC Bot/Factory/RandomPlayerbotFactory.h:56
    static std::string const CreateRandomGuildName();

private:
    std::string const CreateRandomBotName(NameRaceAndGender raceAndGender);


    uint32 accountId;
    static std::map<uint8, std::vector<uint8>> availableRaces;
};

#endif
