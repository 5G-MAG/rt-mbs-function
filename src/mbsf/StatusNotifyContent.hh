#ifndef _MBS_F_STATUS_NOTIFY_CONTENT_HH_
#define _MBS_F_STATUS_NOTIFY_CONTENT_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the content of a StatusNotify request from the MBSTF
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

#include <exception>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "common.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/ModelException.hh"
#include "openapi/model/ProblemCause.hh"
#include "openapi/model/StatusNotifyReqData.h"

MBSF_NAMESPACE_START

/** The content of the StatusNotify request (POST to the callback URI of the Distribution Session subscription) that the MBSTF sends to the MBSF.
 *
 * Pure functions on the content, so that what the MBSF answers to a notification it cannot read can be exercised without a live Open5GS.
 */
namespace statusnotify {

/** What the MBSF answers to a notification it refuses: the cause of the ProblemDetails (which carries the 4xx status), its detail, and its invalidParams. */
struct Refusal {
    fiveg_mag_reftools::ProblemCause cause;
    std::string detail;
    std::map<std::string, std::string> invalidParams;
};

/** The refusal for an exception of the model: the cause it carries when that is a 4xx, otherwise INVALID_MSG_FORMAT, and the attribute it names in invalidParams.
 *
 * What is wrong is in the request, so the answer is a client error whatever the model says.
 */
inline Refusal refusalOfModelError(const fiveg_mag_reftools::ModelException &err)
{
    using fiveg_mag_reftools::ProblemCause;
    Refusal refusal{ProblemCause::INVALID_MSG_FORMAT, err.what(), {}};
    if (err.cause.has_value() && err.cause->statusCode() >= 400 && err.cause->statusCode() < 500) refusal.cause = err.cause.value();
    if (!err.parameter.empty()) {
        refusal.detail = err.parameter + ": " + err.what();
        refusal.invalidParams[err.parameter] = err.what();
    }
    return refusal;
}

/** Reads the @p content of a StatusNotify request. When it is accepted nothing is returned and @p json holds the content parsed; otherwise the refusal.
 *
 * Accepted is content that the model of StatusNotifyReqData reads, which is the content that the notification is then processed from. An attribute that this
 * release does not know, and an event type that it does not know, are not a reason to refuse.
 */
inline std::optional<Refusal> read(const std::string &content, fiveg_mag_reftools::CJson &json)
{
    using fiveg_mag_reftools::ProblemCause;
    /* A notification that the MBSF cannot read is answered with a failure status code and a ProblemDetails with a cause, not by an exception out of the handler.
       Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.8.1; 3GPP TS 29.500 V19.7.1, clause 5.2.7.2. */
    try {
        fiveg_mag_reftools::CJson parsed(fiveg_mag_reftools::CJson::parse(content));
        if (!parsed.isObject()) return Refusal{ProblemCause::INVALID_MSG_FORMAT, "The content of the notification is not a JSON object", {}};
        const reftools::mbsf::StatusNotifyReqData notification(parsed, true);
        json = std::move(parsed);
    } catch (const fiveg_mag_reftools::ModelException &err) {
        return refusalOfModelError(err);
    } catch (const std::exception &err) {
        return Refusal{ProblemCause::INVALID_MSG_FORMAT, std::string("The content of the notification cannot be read: ") + err.what(), {}};
    }
    return std::nullopt;
}

} /* namespace statusnotify */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_STATUS_NOTIFY_CONTENT_HH_ */
