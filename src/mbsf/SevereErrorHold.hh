#ifndef _MBS_F_SEVERE_ERROR_HOLD_HH_
#define _MBS_F_SEVERE_ERROR_HOLD_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: an error the MBSTF reports in the ACTIVE state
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

#include "common.hh"
#include "openapi/model/DistSessionEventType.h"
#include "openapi/model/DistSessionState.h"

MBSF_NAMESPACE_START

namespace severeerror {

using State = reftools::mbsf::DistSessionState::Enum;
using Event = reftools::mbsf::DistSessionEventType::Enum;

/* The MBSF takes the wanted state of a Distribution Session from the schedule of its Ingest Session, in several places (the timer tick, the update of the
 * Ingest Session, the Nmb2 create and update it builds). A Distribution Session that has stopped because of an error would be put back to ACTIVE by the next of
 * them in the same active period. So the error is a hold that is kept with the Distribution Session: effectiveState() is applied wherever the schedule is read,
 * and the hold is released once the schedule is no longer ACTIVE, which is when the next active period begins afresh. */

/** The state the MBSF moves a Distribution Session to when it judges an error to be severe. */
constexpr State STATE_ON_SEVERE_ERROR = reftools::mbsf::DistSessionState::VAL_DEACTIVATING;

/** The state a Distribution Session is left in once the MBSTF has been sent the deactivation. Steps 4c and 4d, the release in the MBSTF and at the MB-SMF
 * which end DEACTIVATING in the life-cycle, are not taken, and the MBSF does not wait for the answer of the MBSTF to a request, so the state does not
 * depend on a message that may never come. It is the state the MBSTF is sent. */
constexpr State STATE_ONCE_DEACTIVATION_ISSUED = reftools::mbsf::DistSessionState::VAL_INACTIVE;

/** Whether an error reported by the MBSTF for a Distribution Session whose state at the MBSF is @p current_state is of a severity that stops it.
 *
 * The specification leaves that judgement to the MBSF. This MBSF takes a DATA_INGEST_FAILURE or a SERVICE_MANAGEMENT_FAILURE reported while the state is
 * ACTIVE to be severe: the MBSTF no longer has the data to send, or the Distribution Session could not start. A failure reported while the state is not
 * ACTIVE is a failure of the establishment, which the MBSF returns to INACTIVE as before.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline bool isSevere(Event event, State current_state)
{
    if (current_state != reftools::mbsf::DistSessionState::VAL_ACTIVE) return false;
    return event == reftools::mbsf::DistSessionEventType::VAL_DATA_INGEST_FAILURE ||
           event == reftools::mbsf::DistSessionEventType::VAL_SERVICE_MANAGEMENT_FAILURE;
}

/** The state to apply to a Distribution Session when its schedule gives @p schedule_state and it is held back by a severe error or not.
 *
 * The deactivation the MBSTF is sent is INACTIVE, and the MBSTF ceases to send for as long as the hold lasts. A hold turns the ACTIVE of the schedule into
 * INACTIVE, and so the DEACTIVATING that an Ingest Session that is always active reads back from the Distribution Session's own state while the deactivation
 * is carried out. It changes nothing else.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline State effectiveState(State schedule_state, bool hold)
{
    if (hold && (schedule_state == reftools::mbsf::DistSessionState::VAL_ACTIVE || schedule_state == reftools::mbsf::DistSessionState::VAL_DEACTIVATING)) {
        return reftools::mbsf::DistSessionState::VAL_INACTIVE;
    }
    return schedule_state;
}

/** Whether a hold is still needed when the schedule gives @p schedule_state: while the schedule is ACTIVE, or reads DEACTIVATING as above.
 *
 * Once it leaves ACTIVE the Distribution Session is where the hold keeps it, and the next active period takes it through ESTABLISHED to ACTIVE as for any
 * other Distribution Session.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline bool holdStillNeeded(State schedule_state)
{
    return schedule_state == reftools::mbsf::DistSessionState::VAL_ACTIVE || schedule_state == reftools::mbsf::DistSessionState::VAL_DEACTIVATING;
}

/** Whether an update by the Application Provider that gives the state @p requested for a Distribution Session whose stored state is @p stored releases its
 * hold: the Application Provider has set a state of its own, which replaces the decision of the MBSF. An update that gives no state, or the state already
 * stored, leaves the hold. */
inline bool holdReleasedByUpdate(State requested, State stored)
{
    return requested != reftools::mbsf::DistSessionState::NO_VAL && requested != stored;
}

/** Whether a Distribution Session that is in @p state, held back or not, is advertised in the User Service Announcement.
 *
 * The Distribution Session that has failed is no longer advertised, nor is one that is DEACTIVATING or INACTIVE.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline bool advertised(State state, bool hold)
{
    if (hold) return false;
    return state == reftools::mbsf::DistSessionState::VAL_ESTABLISHED || state == reftools::mbsf::DistSessionState::VAL_ACTIVE;
}

} // namespace severeerror

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_SEVERE_ERROR_HOLD_HH_ */
