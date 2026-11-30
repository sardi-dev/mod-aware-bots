#include "ACotTriggers.h"
#include "ACotShared.h"
#include "Playerbots.h"
bool ACotTrigger::IsActive()
{
    return ACot::Active(bot, getName());
}
