#ifndef _MBS_F_MBSMF_ACTIVITY_STATUS_HH_
#define _MBS_F_MBSMF_ACTIVITY_STATUS_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the activity status reported to the MB-SMF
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

#include "ogs-proto.h"
#include "mb-smf-service-consumer.h"

#include "common.hh"
#include "openapi/model/DistSessionState.h"

MBSF_NAMESPACE_START

namespace mbsmfactivity {

/** The activity status the MBSF reports to the MB-SMF for an MBS Distribution Session, from the MBS service type of its MBS Session at the MB-SMF
 * and the state of the Distribution Session. */
inline mb_smf_sc_activity_status_e activityStatus(mb_smf_sc_mbs_service_type_e service_type,
                                                  reftools::mbsf::DistSessionState::Enum state)
{
    if (state == reftools::mbsf::DistSessionState::VAL_ACTIVE) return MBS_SESSION_ACTIVITY_STATUS_ACTIVE;
    /* A multicast MBS Session is activated at the MB-SMF when the active period starts, not in the ESTABLISHED state before it.
       Basis: 3GPP TS 23.247 V19.3.0, clause 6.16. */
    if (state == reftools::mbsf::DistSessionState::VAL_ESTABLISHED && service_type == MBS_SERVICE_TYPE_BROADCAST) {
        return MBS_SESSION_ACTIVITY_STATUS_ACTIVE;
    }
    return MBS_SESSION_ACTIVITY_STATUS_INACTIVE;
}

} // namespace mbsmfactivity

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBSMF_ACTIVITY_STATUS_HH_ */
