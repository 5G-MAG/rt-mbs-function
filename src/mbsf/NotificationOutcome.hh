#ifndef _MBS_F_NOTIFICATION_OUTCOME_HH_
#define _MBS_F_NOTIFICATION_OUTCOME_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: what the answer to a notification means for its subscription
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

#include <cstddef>
#include <exception>
#include <string>

#include "common.hh"
#include "openapi/model/CJson.hh"

MBSF_NAMESPACE_START

/** The answer of a notification receiver (the notifUri of an MBS User Data Ingest Session Status Subscription) to a StatusNotify request of the MBSF.
 *
 * A pure function on the status and the content of the answer, so that what the MBSF does with the subscription can be exercised without a live Open5GS.
 */
namespace notifyoutcome {

enum class Outcome {
    DELIVERED,           ///< a 2xx answer: the notification was accepted
    SUBSCRIPTION_GONE,   ///< the receiver says that it has no such subscription: the MBSF terminates the subscription
    FAILED               ///< any other answer or none: the notification is not known to have been delivered
};

/** The application error (the "cause" attribute of a ProblemDetails) in @p content, empty when there is none or the content is not a ProblemDetails. */
inline std::string causeOf(const char *content, std::size_t length)
{
    if (!content || length == 0) return std::string();
    try {
        fiveg_mag_reftools::CJson body(fiveg_mag_reftools::CJson::parse(std::string(content, length)));
        if (!body.isObject()) return std::string();
        fiveg_mag_reftools::CJson cause(body.getObjectItemCaseSensitive("cause"));
        if (cause.isNull() || !cause.isString()) return std::string();
        return std::string(cause);
    } catch (const std::exception &) {
        return std::string();
    }
}

/** What the answer to a notification means: delivered, the subscription is gone at the receiver, or failed.
 *
 * A producer that gets "404 Not Found" with SUBSCRIPTION_NOT_FOUND, or "400 Bad Request" with RESOURCE_CONTEXT_NOT_FOUND, takes its subscription to be no
 * longer valid and terminates it. Any other answer outside 2xx leaves the subscription as it was.
 * Basis: 3GPP TS 29.500 V19.7.1, clause 6.2.3.
 */
inline Outcome classify(int status, const char *content, std::size_t length)
{
    if (status >= 200 && status < 300) return Outcome::DELIVERED;
    if (status == 404 && causeOf(content, length) == "SUBSCRIPTION_NOT_FOUND") return Outcome::SUBSCRIPTION_GONE;
    if (status == 400 && causeOf(content, length) == "RESOURCE_CONTEXT_NOT_FOUND") return Outcome::SUBSCRIPTION_GONE;
    return Outcome::FAILED;
}

} // namespace notifyoutcome

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_NOTIFICATION_OUTCOME_HH_ */
