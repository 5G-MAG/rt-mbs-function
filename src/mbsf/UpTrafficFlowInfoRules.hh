#ifndef _MBS_F_UP_TRAFFIC_FLOW_INFO_RULES_HH_
#define _MBS_F_UP_TRAFFIC_FLOW_INFO_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the User Plane traffic flow information of a Distribution Session sent to the MBSTF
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

#include <memory>

#include "common.hh"
#include "openapi/model/DistSession.h"
#include "openapi/model/UpTrafficFlowInfo.h"

MBSF_NAMESPACE_START

namespace uptrafficflowinfo {

/** Gives the Distribution Session of a request to the MBSTF its upTrafficFlowInfo, when there is one.
 *
 * A Packet Distribution Session in the packet forward only mode has none: the property is left out of the request, it is not written as null.
 *
 * \param dist_session  the Distribution Session that the request carries.
 * \param info          the traffic flow of the session, null when the session has none.
 */
inline void apply(reftools::mbsf::DistSession &dist_session, const std::shared_ptr<reftools::mbsf::UpTrafficFlowInfo> &info)
{
    /* The property is conditional and has no null value, so a session without it is sent without the property.
       Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.6.2.4. */
    dist_session.setUpTrafficFlowInfo(info ? reftools::mbsf::DistSession::UpTrafficFlowInfoType(info)
                                           : reftools::mbsf::DistSession::UpTrafficFlowInfoType());
}

} /* namespace uptrafficflowinfo */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_UP_TRAFFIC_FLOW_INFO_RULES_HH_ */
