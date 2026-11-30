#pragma once

namespace TbcOutland70Policy
{
inline bool FocusAdd(bool dps, bool tank, bool encounter, bool valid, bool alreadyTarget)
{
    return dps && !tank && encounter && valid && !alreadyTarget;
}
inline unsigned BossForAdd(unsigned entry)
{
    switch (entry)
    {
        case 17621: case 17622: case 17623: case 17695: return 16808;
        case 17954: return 17798;
        case 17951: return 17796;
        case 19953: return 17975;
        case 19949: return 17977;
        case 20083: case 20078: return 17976;
        case 21466: case 21467: return 20912;
        default: return 0;
    }
}
inline bool EligibleAdd(unsigned entry, bool activeDistiller, bool encounter)
{
    return BossForAdd(entry) && encounter && (entry != 17954 || activeDistiller);
}
inline bool ProtectMedivh(unsigned map, unsigned entry)
{
    return map == 269 && entry == 15608;
}
inline bool EscortThreat(bool attacksEscort, bool corruptingEscort, float distance)
{
    // Portal mobs within this range trigger Medivh's corruption script.
    return attacksEscort || corruptingEscort || distance < 15.0f;
}
inline bool Retreat(bool danger, bool eligible, float distance, float safeDistance)
{
    return danger && eligible && distance < safeDistance;
}
inline bool Spread(bool danger, bool tank, bool neighbor)
{
    return danger && !tank && neighbor;
}
inline bool BlockHarm(bool protectedTarget, bool harmful)
{
    return protectedTarget && harmful;
}
inline bool InterruptMindRend(bool casting)
{
    return casting;
}
}
