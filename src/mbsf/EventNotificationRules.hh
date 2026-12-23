#ifndef _MBS_F_EVENT_NOTIFICATION_RULES_HH_
#define _MBS_F_EVENT_NOTIFICATION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the EventNotification of an MBS User Data Ingest Session Status Subscription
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
#include <optional>
#include <string>

#include "common.hh"
#include "openapi/model/Event.h"
#include "openapi/model/EventNotification.h"
#include "openapi/model/MbsSessionId.h"

MBSF_NAMESPACE_START

/** What an EventNotification of the status of an MBS User Data Ingest Session carries.
 *
 * A pure function on the values of the event, so that what the notification names can be exercised without a live Open5GS.
 */
namespace eventnotification {

/** The EventNotification of the event @p event observed at @p time_stamp.
 *
 * @p mbs_dist_session_id names the Distribution Session the event relates to, nothing when it relates to the Ingest Session as a whole.
 * @p mbs_session_id is the MBS Session Identifier of that Distribution Session, if it has one yet; it is carried only beside @p mbs_dist_session_id. */
inline std::shared_ptr<reftools::mbsf::EventNotification> make(const std::shared_ptr<reftools::mbsf::Event> &event, const std::string &time_stamp,
                                                               const std::optional<std::string> &mbs_dist_session_id,
                                                               const std::optional<std::string> &status_add_info,
                                                               const std::shared_ptr<reftools::mbsf::MbsSessionId> &mbs_session_id)
{
    std::shared_ptr<reftools::mbsf::EventNotification> event_notification(new reftools::mbsf::EventNotification());
    event_notification->setStatusEvent(event);
    event_notification->setMbsDisSessionId(mbs_dist_session_id);
    /* The MBS Session Identifier is only meaningful beside the Distribution Session it belongs to.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.10. */
    if (mbs_dist_session_id && mbs_session_id) event_notification->setMbsSessionId(mbs_session_id);
    event_notification->setStatusAddInfo(status_add_info);
    event_notification->setTimeStamp(time_stamp);
    return event_notification;
}

} // namespace eventnotification

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_EVENT_NOTIFICATION_RULES_HH_ */
