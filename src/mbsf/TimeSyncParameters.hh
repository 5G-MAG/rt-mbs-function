#ifndef _MBS_F_TIME_SYNC_PARAMETERS_HH_
#define _MBS_F_TIME_SYNC_PARAMETERS_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Time Synchronization Parameters of an announced MBS Distribution Session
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

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/TimeServiceEndpointParameters.h"
#include "openapi/model/TimeSynchronizationParameters.h"

MBSF_NAMESPACE_START

/** The time synchronisation an MBSF announces for its MBS Distribution Sessions: whether the NR SIB9 is transmitted, and the time service endpoints of the
 * MBS AS, in order of precedence.
 *
 * Nothing in the specifications says how the MBSF learns either. The MBS AS hosts the time service (MBS-9 is not further defined) and whether SIB9 is sent is
 * a property of the radio network, so the operator gives both to the MBSF in its configuration (mbsf.timeSynchronization, which is this implementation's
 * own configuration and not a specified interface).
 */
namespace timesync {

/** One time service endpoint of the MBS AS, as TimeServiceEndpointParameters. */
struct Endpoint {
    std::string protocolScheme;
    std::string endpoint;
    std::optional<int32_t> accuracy;
};

/** The configured time synchronisation. */
struct Parameters {
    bool ranTimeTransmitted = false;
    std::vector<Endpoint> timeServiceEndpoints;
};

/** Whether @p scheme is a term of the controlled vocabulary of timing schemes.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause C.3.
 */
inline bool isTimingScheme(const std::string &scheme)
{
    return scheme == "urn:mpeg:dash:utc:sntp:2014" || scheme == "urn:mpeg:dash:utc:http-xsdate:2014";
}

/** What is wrong with @p parameters as an announcement, or nothing when it can be announced.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.11.
 */
inline std::optional<std::string> violation(const Parameters &parameters)
{
    if (!parameters.ranTimeTransmitted && parameters.timeServiceEndpoints.empty()) {
        return "ranTimeTransmitted is not true, so at least one time service endpoint is needed";
    }
    for (const auto &endpoint : parameters.timeServiceEndpoints) {
        if (!isTimingScheme(endpoint.protocolScheme)) {
            return "protocolScheme \"" + endpoint.protocolScheme + "\" is not a timing scheme of the controlled vocabulary";
        }
        if (endpoint.endpoint.empty()) return "a time service endpoint has no endpoint address";
        if (endpoint.accuracy && *endpoint.accuracy < 1) return "accuracy is not a positive number of milliseconds";
    }
    return std::nullopt;
}

/** TimeSynchronizationParameters as the announcement carries it.
 *
 * The OpenAPI of TS 26.517 clause A.2.1 gives protocolScheme the type string and, under it, an items keyword that has no meaning for a string. The model
 * generated from it takes the keyword for an array, and would announce "protocolScheme": ["urn:..."]. The data type of the property is a string (table
 * 5.2.11-2: “protocolScheme | Uri | M | 1”), so each endpoint is written as one.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.11.
 */
class WireParameters : public reftools::mbsf::TimeSynchronizationParameters {
public:
    fiveg_mag_reftools::CJson toJSON(bool as_request = false) const override
    {
        fiveg_mag_reftools::CJson json(reftools::mbsf::TimeSynchronizationParameters::toJSON(as_request));
        fiveg_mag_reftools::CJson endpoints(json.getObjectItemCaseSensitive("timeServiceEndpoints"));
        for (std::size_t i = 0; i < endpoints.arraySize(); i++) {
            fiveg_mag_reftools::CJson endpoint(endpoints.index(i));
            fiveg_mag_reftools::CJson scheme(endpoint.getObjectItemCaseSensitive("protocolScheme"));
            if (scheme.isArray() && scheme.arraySize() == 1 && scheme.index(0).isString()) {
                endpoint.set("protocolScheme", fiveg_mag_reftools::CJson::newString(std::string(scheme.index(0))));
            }
        }
        return json;
    }
};

/** The model of @p parameters, which the caller has found free of violation().
 *
 * ranTimeTransmitted is written only when true: absent it is taken to be false. The endpoints are in the order given, the first with the highest priority.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.11.
 */
inline std::shared_ptr<reftools::mbsf::TimeSynchronizationParameters> model(const Parameters &parameters)
{
    auto model = std::make_shared<WireParameters>();
    if (parameters.ranTimeTransmitted) model->setRanTimeTransmitted(true);
    for (const auto &endpoint : parameters.timeServiceEndpoints) {
        auto item = std::make_shared<reftools::mbsf::TimeServiceEndpointParameters>();
        item->addProtocolScheme(endpoint.protocolScheme);
        item->setEndpoint(endpoint.endpoint);
        if (endpoint.accuracy) item->setAccuracy(endpoint.accuracy);
        model->addTimeServiceEndpoints(item);
    }
    return model;
}

} // namespace timesync

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_TIME_SYNC_PARAMETERS_HH_ */
