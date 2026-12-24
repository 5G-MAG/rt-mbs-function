#ifndef _MBS_F_SESSION_ANNOUNCEMENT_RULES_HH_
#define _MBS_F_SESSION_ANNOUNCEMENT_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: which Distribution Sessions of an Ingest Session are in its announcement
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include <vector>

#include "SevereErrorHold.hh"
#include "common.hh"

MBSF_NAMESPACE_START

/** The Distribution Sessions that the announcement of an Ingest Session describes, pure functions on the values given.
 *
 * The announcement of a Distribution Session belongs to the Distribution Session that is ESTABLISHED or ACTIVE, and each Distribution Session is advertised as it
 * is established, so the announcement of an Ingest Session is made when one of its Distribution Sessions is, and describes the ones that are advertised.
 * A Distribution Session that was announced keeps its description when the schedule has it INACTIVE or DEACTIVATING between the active periods, as the whole
 * announcement was kept there before; one that the MBSF stopped after a severe error, or is releasing or establishing again, is left out (SevereErrorHold.hh).
 */
namespace sessionannouncement {

/** What the announcement needs to know of one Distribution Session. */
struct Member {
    severeerror::State state;   ///< the state of the Distribution Session
    bool withheld;              ///< stopped after a severe error, or being released or established (ContextData::advertisementWithheld())
    bool announcedBefore;       ///< it has been ESTABLISHED or ACTIVE and not withheld at some time (announcedBefore())
};

/** The value of the mark of a Distribution Session that has been announced, once it has been seen in a state that is advertised.
 *
 * \param marked    the mark it has.
 * \param state     its state.
 * \param withheld  whether it is withheld.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
inline bool announcedBefore(bool marked, severeerror::State state, bool withheld)
{
    return marked || severeerror::advertised(state, withheld);
}

/** Whether the Distribution Session is advertised at this moment: ESTABLISHED or ACTIVE, and not withheld.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
inline bool advertisedNow(const Member &member)
{
    return severeerror::advertised(member.state, member.withheld);
}

/** Whether the announcement describes the Distribution Session.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
inline bool described(const Member &member)
{
    if (member.withheld) return false;
    return member.announcedBefore || advertisedNow(member);
}

/** Whether at least one Distribution Session is advertised: the announcement is made, or made again.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline bool anyAdvertised(const std::vector<Member> &members)
{
    for (const Member &member : members) {
        if (advertisedNow(member)) return true;
    }
    return false;
}

/** Whether every Distribution Session is advertised, which is the condition for the announcement in the answers to the Application Provider.
 *
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.2. */
inline bool allAdvertised(const std::vector<Member> &members)
{
    for (const Member &member : members) {
        if (!advertisedNow(member)) return false;
    }
    return true;
}

} // namespace sessionannouncement

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_SESSION_ANNOUNCEMENT_RULES_HH_ */
