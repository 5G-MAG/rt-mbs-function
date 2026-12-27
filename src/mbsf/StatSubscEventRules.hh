#ifndef _MBS_F_STAT_SUBSC_EVENT_RULES_HH_
#define _MBS_F_STAT_SUBSC_EVENT_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the events of an MBS User Data Ingest Session Status Subscription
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

#include <cstddef>
#include <memory>
#include <string>

#include "common.hh"
#include "openapi/model/Event.h"
#include "openapi/model/ModelException.hh"
#include "openapi/model/ProblemCause.hh"
#include "openapi/model/SubscribedEvent.h"

MBSF_NAMESPACE_START

namespace statsubscevents {

/** Whether @p event is one that TS 29.580 calls an "MBS Distribution Session" level event, or says of the Distribution Session, as opposed to one of the
 * Ingest Session. These are the events whose subscription has to name the Distribution Session.
 *
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.3.4.
 */
inline bool distSessionEvent(const reftools::mbsf::Event &event)
{
    switch (event.getValue()) {
    case reftools::mbsf::Event::VAL_DIST_SESS_STARTING:
    case reftools::mbsf::Event::VAL_DIST_SESS_STARTED:
    case reftools::mbsf::Event::VAL_DIST_SESS_TERMINATED:
    case reftools::mbsf::Event::VAL_DIST_SESS_SERV_MNGT_FAILURE:
    case reftools::mbsf::Event::VAL_DIST_SESS_POL_CRTL_FAILURE:
    case reftools::mbsf::Event::VAL_DATA_INGEST_FAILURE:
    case reftools::mbsf::Event::VAL_DIST_SESS_ACTIVATED:
    case reftools::mbsf::Event::VAL_DIST_SESS_EST_FAILURE:
        return true;
    default:
        return false;
    }
}

/** Refuses the events @p event_subscs (the eventSubscs of a subscription or of its modification) when one of a Distribution Session has no mbsDistSessionId:
 * throws a ModelException with the cause MANDATORY_IE_MISSING and the parameter eventSubscs[index].mbsDistSessionId.
 *
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.8.
 */
template<typename EventList>
inline void requireDistSessionIds(const EventList &event_subscs)
{
    std::size_t index = 0;
    for (const auto &item : event_subscs) {
        const std::size_t position = index++;
        if (!item || !*item) continue;
        const std::shared_ptr<reftools::mbsf::SubscribedEvent> &subscribed_event = *item;
        const std::shared_ptr<reftools::mbsf::Event> &status_event = subscribed_event->getStatusEvent();
        if (!status_event || !distSessionEvent(*status_event)) continue;
        if (subscribed_event->getMbsDistSessionId().has_value()) continue;
        throw fiveg_mag_reftools::ModelException("mbsDistSessionId must be present for an event of an MBS Distribution Session", "SubscribedEvent",
                                                 "eventSubscs[" + std::to_string(position) + "].mbsDistSessionId",
                                                 fiveg_mag_reftools::ProblemCause::MANDATORY_IE_MISSING);
    }
}

} // namespace statsubscevents

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_STAT_SUBSC_EVENT_RULES_HH_ */
