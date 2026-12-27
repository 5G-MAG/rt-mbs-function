#ifndef _MBS_F_MBS_SESSION_STATUS_RULES_HH_
#define _MBS_F_MBS_SESSION_STATUS_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the events that the MB-SMF gives rise to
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

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "common.hh"
#include "SubscribedEvents.hh"
#include "openapi/model/ProblemCause.hh"

MBSF_NAMESPACE_START

/** The MBS User Data Ingest Session Status events that the MBSF raises when the MB-SMF reports at Nmb1.
 *
 * The MB-SMF reports the delivery status of a Broadcast MBS Session (BROADCAST_DELIVERY_STATUS of TS 29.532): STARTED when the MBS Session is started,
 * TERMINATED when it is released. The events that TS 26.502 stimulates by Nmb1 are Session started and Session released, and User Data delivery started
 * for a Broadcast MBS Session, which are SESSION_STARTED, SESSION_RELEASED and DELIVERY_STARTED. The MB-SMF has no other report for the start of the
 * delivery than the status STARTED, so that one report is the stimulus of both Session started and User Data delivery started (an assumption: the
 * specifications give no separate indication).
 *
 * A refusal by the MB-SMF to create the MBS Session is the Distribution Session service management failure, which Nmb1 stimulates.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.2.
 */
namespace mbssessionstatus {

/** The events, with the additional information each carries, that a delivery status of the MB-SMF gives rise to. */
inline std::vector<std::pair<SubscribedEvents::EventTypeBitMask, std::string>> eventsForDeliveryStatus(bool delivery_started)
{
    if (delivery_started) {
        return {
            {SubscribedEvents::SESSION_STARTED, "The MB-SMF reports that the MBS Session is started"},
            {SubscribedEvents::DELIVERY_STARTED, "The MB-SMF reports that the MBS Session has started to deliver user data"}
        };
    }
    return {{SubscribedEvents::SESSION_RELEASED, "The MB-SMF reports that the MBS Session is released"}};
}

/** The additional information of the Distribution Session service management failure for an MB-SMF that refused the MBS Session with @p cause. */
inline std::string serviceManagementFailureInfo(const std::optional<fiveg_mag_reftools::ProblemCause> &cause)
{
    std::string info("The MB-SMF refused the MBS Session");
    if (cause) info += ": " + cause->cause();
    return info;
}

/** The additional information of the Distribution Session policy control failure for a PCF that refused the MBS Application Session Context with @p cause. */
inline std::string policyControlFailureInfo(const std::optional<fiveg_mag_reftools::ProblemCause> &cause)
{
    std::string info("The PCF refused the MBS Application Session Context");
    if (cause) info += ": " + cause->cause();
    return info;
}

} // namespace mbssessionstatus

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBS_SESSION_STATUS_RULES_HH_ */
