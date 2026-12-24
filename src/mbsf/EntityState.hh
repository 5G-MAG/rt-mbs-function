#ifndef _MBS_F_ENTITY_STATE_HH_
#define _MBS_F_ENTITY_STATE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the state of the entity of a Distribution Session that an Application Provider provisioned
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the “License”).  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an “AS IS” BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include "common.hh"
#include "openapi/model/DistSessionState.h"

MBSF_NAMESPACE_START

/** The state of the MBS Distribution Session entity that the MBSF keeps (the state parameter of its information entity, which the Application Provider reads in the
 * answers of Nmbsf_MBSUserDataIngestSession).
 *
 * A Distribution Session is INACTIVE when it is first provisioned in the MBSF, and so is its replica in the MBSTF. The entity is held INACTIVE until the MBSTF has created
 * the replica, so the answer to the provisioning says INACTIVE, and it then moves to the state that the schedule asks for, which the MB-SMF is told and the subscribers are
 * told of. If the MBSTF does not create the replica the entity stays INACTIVE. While it is held, the schedule is asked with the state that the Application Provider gave
 * when it provisioned (if the MBSF takes one), as the INACTIVE of the entity is not what the Application Provider asked for.
 *
 * Pure functions, so the rules can be exercised without a live Open5GS.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
namespace entitystate {

using State = reftools::mbsf::DistSessionState::Enum;

/** What the move of the entity to the state of the schedule does outside the entity: the daemon gives its own, the tests a fake. */
class Peers {
public:
    virtual ~Peers() = default;
    /** The entity holds @p state from now on (the information entity and the information of the Distribution Session). */
    virtual void store(State state) = 0;
    /** The MBS Session at the MB-SMF is given the activity status that the state of the entity stands for. */
    virtual void activityAtMbsmf(State state) = 0;
    /** The subscribers of the Application Provider are told, as for any change of the entity. */
    virtual void notifySubscribers(State state) = 0;
};

/** The state that the entity of a Distribution Session is to hold, given the state @p wanted that the schedule asks for: INACTIVE while the entity is held.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline State stored(bool held, State wanted)
{
    return held ? reftools::mbsf::DistSessionState::VAL_INACTIVE : wanted;
}

/** The state that the schedule is asked with: what the Application Provider asked for while the entity is held, and the state of the entity after.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
template <typename T>
inline const T &scheduleInput(bool held, const T &asked, const T &entity)
{
    return held ? asked : entity;
}

/** Whether the entity of a Distribution Session that is held moves to the state of the schedule now: the MBSTF has created the replica (it has given its
 * identifier), the creation did not fail, and the Distribution Session is not being released or established again, which has its own steps.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline bool movesToSchedule(bool held, bool replica_created, bool creation_failed, bool in_release)
{
    return held && replica_created && !creation_failed && !in_release;
}

/** The entity that was held moves to @p wanted, the state of the schedule, when the replica has been created: it is held no more, and where the state is another one than
 * INACTIVE it is stored, given to the MB-SMF and told to the subscribers, in that order. Nothing happens to an entity that is not held, or whose replica has not been created
 * (it stays INACTIVE, as when the MBSTF does not create the replica). Returns whether the entity changed its state.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline bool moveToSchedule(bool &held, State &state, State wanted, bool replica_created, bool creation_failed, bool in_release, Peers &peers)
{
    if (!movesToSchedule(held, replica_created, creation_failed, in_release)) return false;
    held = false;
    if (wanted == state) return false;
    state = wanted;
    peers.store(wanted);
    peers.activityAtMbsmf(wanted);
    peers.notifySubscribers(wanted);
    return true;
}

} // namespace entitystate

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_ENTITY_STATE_HH_ */
