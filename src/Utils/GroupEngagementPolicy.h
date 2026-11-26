#ifndef AWARE_BOTS_GROUP_ENGAGEMENT_POLICY_H
#define AWARE_BOTS_GROUP_ENGAGEMENT_POLICY_H

// Walk the group references without depending on game types. The predicate tests each member's combat pairing.
namespace GroupEngagementPolicy
{
template<class Reference, class Next, class Engaged>
bool AnyMemberEngaged(Reference* first, Next next, Engaged engaged)
{
    for (Reference* ref = first; ref; ref = next(ref))
        if (engaged(ref))
            return true;
    return false;
}
}

#endif
