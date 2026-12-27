#ifndef _MBS_F_REPLICA_STATE_HH_
#define _MBS_F_REPLICA_STATE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the state of the replica of a Distribution Session when it is created in the MBSTF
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
#include "openapi/model/DistSessionState.h"

MBSF_NAMESPACE_START

namespace replicastate {

using State = reftools::mbsf::DistSessionState::Enum;

/** The state that the replica of a Distribution Session has in the body of its creation in the MBSTF (distSessionState of the DistSession, which the Nmb2 API requires).
 *
 * A Distribution Session that an MBS Application Provider has provisioned is INACTIVE when the MBSF provisions its replica in the MBSTF, whatever its schedule says, and the
 * MBSF moves the replica to the state of the schedule with an update once the MBSTF has answered. A Distribution Session of the MBSF itself (the one of the announcement channel)
 * is no replica of one that an Application Provider provisioned, and is created in the state it is to be in.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline State atCreate(State wanted, bool provisioned_by_application_provider)
{
    return provisioned_by_application_provider ? reftools::mbsf::DistSessionState::VAL_INACTIVE : wanted;
}

/** Whether a replica that was last asked to be in \p last_requested has to be moved to \p wanted, the state of the schedule: the update that follows the creation.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
inline bool needsMove(State wanted, State last_requested)
{
    return wanted != last_requested;
}

} // namespace replicastate

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_REPLICA_STATE_HH_ */
