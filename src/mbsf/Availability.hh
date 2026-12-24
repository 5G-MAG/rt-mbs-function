#ifndef _MBS_F_AVAILABILITY_HH_
#define _MBS_F_AVAILABILITY_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the NF and the NF services that the operator has put out of service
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

/* The server callback answers a request that is for the NF, or for a service, that mbsf.unavailable names (AvailabilityRules.hh) with the 500 and the cause NF_FAILOVER or
 * NF_SERVICE_FAILOVER, before the request reaches anything else. Without the setting nothing changes. */

#include <string>

#include "ogs-sbi.h"

#include "common.hh"
#include "AvailabilityRules.hh"
#include "StreamProblem.hh"

MBSF_NAMESPACE_START

namespace availability {

/** The settings of mbsf.unavailable. */
inline Settings &settings()
{
    static Settings current;
    return current;
}

/** Takes the value of mbsf.unavailable; what is wrong with it, or an empty string. */
inline std::string configure(const std::string &value)
{
    std::string problem;
    const std::optional<Settings> parsed = parse(value, problem);
    if (!parsed) return problem;
    settings() = *parsed;
    return std::string();
}

/** For the server callback: answers a request that is for an NF or a service that is not available, with the 500 and the cause on the stream of the request, and returns true, so
 * that the request does not go on. \p data is the stream id that the server hands to its callback.
 * Basis: 3GPP TS 29.500 V19.7.1, Table 5.2.7.2-1. */
inline bool rejected(ogs_sbi_request_t *request, void *data)
{
    const Settings &current = settings();
    if (!current.nfUnavailable && current.unavailableServices.empty()) return false;
    const std::string service = serviceOf(request->h.uri ? request->h.uri : "");
    const char *cause = causeFor(current, service);
    if (!cause) return false;
    ogs_warn("[%s] Request rejected [%d] %s", service.c_str(), OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR, cause);
    return streamproblem::send(data, OGS_SBI_HTTP_STATUS_INTERNAL_SERVER_ERROR, "Internal Server Error", cause,
                               current.nfUnavailable ? "The NF is not available" : "The NF service is not available", service.c_str());
}

} // namespace availability

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_AVAILABILITY_HH_ */
