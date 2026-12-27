#ifndef _MBS_F_DIST_SESSION_SUBSCRIPTION_RULES_HH_
#define _MBS_F_DIST_SESSION_SUBSCRIPTION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the status subscription that the MBSF makes at the MBSTF with a Distribution Session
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
#include <vector>

#include "common.hh"
#include "openapi/model/DistSessionEventType.h"
#include "openapi/model/DistSessionSubscription.h"

MBSF_NAMESPACE_START

/** What the DistSessionSubscription of the creation of a Distribution Session at the MBSTF carries.
 *
 * A pure function on the values it is given, so that what the subscription names can be exercised without a live Open5GS.
 */
namespace distsessionsubscription {

/** The subscription to the events of the Distribution Session that the MBSF asks the MBSTF to notify.
 *
 * \param notify_uri  where the MBSTF sends the notifications.
 * \param notify_correlation_id  the correlation id the notifications carry back, nothing when empty.
 * \param own_nf_instance_id  the NF Instance ID of the MBSF, which is the NF service consumer, or nullptr or empty when it has none.
 * \param suggested_expiry_time  the time up to which the subscription is desired to be kept active, the MBSTF is not told one when it is absent.
 */
inline std::shared_ptr<reftools::mbsf::DistSessionSubscription> make(const std::string &notify_uri, const std::string &notify_correlation_id,
                                                                     const char *own_nf_instance_id,
                                                                     const std::optional<std::string> &suggested_expiry_time = std::nullopt)
{
    using reftools::mbsf::DistSessionEventType;

    const std::vector<DistSessionEventType::Enum> event_enums = {
        DistSessionEventType::VAL_DATA_INGEST_FAILURE,
        DistSessionEventType::VAL_SESSION_DEACTIVATED,
        DistSessionEventType::VAL_SESSION_ACTIVATED,
        DistSessionEventType::VAL_SERVICE_MANAGEMENT_FAILURE,
        DistSessionEventType::VAL_DATA_INGEST_SESSION_ESTABLISHED,
        DistSessionEventType::VAL_DATA_INGEST_SESSION_TERMINATED
    };

    reftools::mbsf::DistSessionSubscription::EventListType events;
    for (auto event_enum : event_enums) {
        std::shared_ptr<DistSessionEventType> event(new DistSessionEventType());
        *event = event_enum;
        events.emplace_back(std::move(event));
    }

    std::shared_ptr<reftools::mbsf::DistSessionSubscription> subscription(new reftools::mbsf::DistSessionSubscription());
    subscription->setEventList(std::move(events));
    subscription->setNotifyUri(notify_uri);
    if (!notify_correlation_id.empty()) subscription->setNotifyCorrelationId(notify_correlation_id);
    /* The MBSF is the NF service consumer, and the MBSTF is told which instance it is whenever the MBSF has an NF Instance ID.
       Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.6.2.10. */
    if (own_nf_instance_id && *own_nf_instance_id) subscription->setNfcInstanceId(std::string(own_nf_instance_id));
    /* The expiry time that the MBSF suggests is in the subscription creation request.
       Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.6.2.10. */
    if (suggested_expiry_time && !suggested_expiry_time->empty()) subscription->setExpiryTime(*suggested_expiry_time);
    return subscription;
}

} // namespace distsessionsubscription

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_DIST_SESSION_SUBSCRIPTION_RULES_HH_ */
