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
#include <cctype>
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
 * With @p endpoints_may_follow the number of endpoints is not judged: the configuration is read before the address of the MBS AS, which gives the default
 * endpoint, is known to the check, so it is judged on what is announced (announced()).
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.11.
 */
inline std::optional<std::string> violation(const Parameters &parameters, bool endpoints_may_follow = false)
{
    if (!endpoints_may_follow && !parameters.ranTimeTransmitted && parameters.timeServiceEndpoints.empty()) {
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

/** The time service endpoint of the MBS AS co-located with the MBSTF, when the MBSF knows its address.
 *
 * The MBS AS of the MBSTF answers a GET of /time on its address with the UTC date and time as an xs:dateTime, the representation of the scheme
 * urn:mpeg:dash:utc:http-xsdate:2014. The MBSF knows that address as the base locator of mbsf.objectRepairParameters when that says the MBS AS is the one
 * co-located with the MBSTF (hostedBy: mbstf); the address of any other MBS AS says nothing of a time service. No accuracy is claimed for the clock of
 * the host, so the default of the clause applies.
 *
 * \param hosted_by_mbstf  whether the MBS AS of the base locator is the one co-located with the MBSTF.
 * \param mbs_as_base_locator  its address as an HTTP URL, with or without a trailing slash.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause C.3.
 */
inline std::optional<Endpoint> mbsAsTimeService(bool hosted_by_mbstf, const std::optional<std::string> &mbs_as_base_locator)
{
    if (!hosted_by_mbstf || !mbs_as_base_locator) return std::nullopt;
    std::string base(*mbs_as_base_locator);
    while (!base.empty() && base.back() == '/') base.pop_back();
    const std::string::size_type scheme_end = base.find("://");
    if (scheme_end == std::string::npos || scheme_end + 3 >= base.size()) return std::nullopt;
    std::string scheme(base.substr(0, scheme_end));
    for (auto &c : scheme) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (scheme != "http" && scheme != "https") return std::nullopt;
    Endpoint endpoint;
    endpoint.protocolScheme = "urn:mpeg:dash:utc:http-xsdate:2014";
    endpoint.endpoint = base + "/time";
    return endpoint;
}

/** What is announced, given the time synchronisation the operator has configured and the time service of the MBS AS, if the MBSF knows one.
 *
 * What the operator lists or says stays as it is: endpoints listed are the operator's own choice, and ranTimeTransmitted true without any is the operator
 * relying on SIB9, whose wallclock the time source of an MBS AS is only required to match where both are offered, which the MBSF cannot know of a clock.
 * Without either, the time service of the MBS AS is the one endpoint, so that the network provides at least one of the two options, and nothing is claimed of
 * SIB9. Without an MBS AS that is known the configuration stands as it is: nothing when there is none, which clause 5.2.4 reads as the use of SIB9.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.2.7.
 */
inline std::optional<Parameters> announced(const std::optional<Parameters> &configured, const std::optional<Endpoint> &mbs_as_time_service)
{
    if (configured && (configured->ranTimeTransmitted || !configured->timeServiceEndpoints.empty())) return configured;
    if (!mbs_as_time_service) return configured;
    Parameters parameters;
    if (configured) parameters = *configured;
    parameters.timeServiceEndpoints.push_back(*mbs_as_time_service);
    return parameters;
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
