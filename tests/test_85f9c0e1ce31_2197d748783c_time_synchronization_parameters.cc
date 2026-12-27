/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Time Synchronization Parameters of an announced MBS Distribution Session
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

/* Cases 85f9c0e1ce31 and 2197d748783c, the time synchronisation an MBSF announces for an MBS Distribution Session.
 *
 * TS 26.517 V19.3.0 clause 5.2.11: “The Time Synchronization Parameters object indicates how the MBS Client obtains for an MBS Distribution Session a wallclock that is synchronised with the MBSTF, and possibly the MBS AS.”
 * TS 26.517 V19.3.0 clause 5.2.11: “If ranTimeTransmitted is set false or absent, the NR SIB9 is either not present, or it does not fulfil the above requirements. In this case, the timeServiceEndpoints attribute shall be present and shall contain at least one entry.”
 * TS 26.517 V19.3.0 clause 5.2.11: “If multiple time service endpoints are specified, their order indicates their relative precedence, the first having the highest priority, and the last having the lowest.”
 * TS 26.517 V19.3.0 clause 5.2.11: “The scheme identifier for the time service drawn from the controlled vocabulary specified in clause C.3.”
 * TS 26.517 V19.3.0 clause 5.2.11: “If absent, the default accuracy is assumed to be a tolerance of ±1000 ms.”
 * TS 26.517 V19.3.0 clause 5.2.4: “If omitted, SIB9 presence and usage shall be signalled as defined in clause 4.2.7 of TS 26.502 [6] and shall be used by the MBS Client for time synchronization, if needed.”
 * TS 26.517 V19.3.0 clause C.3: “urn:mpeg:dash:utc:sntp:2014”
 * TS 26.517 V19.3.0 clause C.3: “urn:mpeg:dash:utc:http-xsdate:2014”
 *
 * The specifications do not say how the MBSF learns whether SIB9 is transmitted or where the MBS AS hosts its time service, so the operator gives both in the
 * MBSF configuration. The rules on what is announced are timesync::violation(), which the configuration is checked with, and timesync::model(), which builds
 * what DistributionSessionDesc::setTimeSynchronizationParameters() puts into the description of each Distribution Session. With no configuration the
 * description has none, which clause 5.2.4 reads as SIB9. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "DistributionSessionDesc.hh"
#include "TimeSyncParameters.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/DistributionMethod.h"

using fiveg_mag_reftools::CJson;
using com::fiveg_mag::ref_tools::mbsf::DistributionSessionDesc;
namespace timesync = com::fiveg_mag::ref_tools::mbsf::timesync;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static const char *SNTP = "urn:mpeg:dash:utc:sntp:2014";
static const char *XSDATE = "urn:mpeg:dash:utc:http-xsdate:2014";

static timesync::Endpoint endpoint(const std::string &scheme, const std::string &address, std::optional<int32_t> accuracy = std::nullopt)
{
    timesync::Endpoint e;
    e.protocolScheme = scheme;
    e.endpoint = address;
    e.accuracy = accuracy;
    return e;
}

static std::string string_of(const CJson &json, const char *name)
{
    CJson member(json.getObjectItemCaseSensitive(name));
    return member.isString() ? std::string(member) : std::string("<not a string>");
}

int main(int, char *[])
{
    /* 2197d748783c: without SIB9 the endpoints have to be there. */
    {
        timesync::Parameters none;
        CHECK(timesync::violation(none).has_value(), "no SIB9 and no endpoint is refused");

        timesync::Parameters sib9;
        sib9.ranTimeTransmitted = true;
        CHECK(!timesync::violation(sib9).has_value(), "SIB9 transmitted and no endpoint is accepted, the endpoints may be absent");

        timesync::Parameters endpoints_only;
        endpoints_only.timeServiceEndpoints.push_back(endpoint(XSDATE, "https://time.example.org/now"));
        CHECK(!timesync::violation(endpoints_only).has_value(), "no SIB9 and one endpoint is accepted");

        timesync::Parameters both;
        both.ranTimeTransmitted = true;
        both.timeServiceEndpoints.push_back(endpoint(SNTP, "time.example.org"));
        CHECK(!timesync::violation(both).has_value(), "SIB9 transmitted and an endpoint is accepted, the endpoints may be present");
    }

    /* The protocol scheme is a term of the vocabulary of C.3, an endpoint has an address, an accuracy is positive. */
    {
        timesync::Parameters p;
        p.timeServiceEndpoints.push_back(endpoint("urn:mpeg:dash:utc:ntp:2014", "time.example.org"));
        CHECK(timesync::violation(p).has_value(), "a scheme outside the vocabulary is refused");

        timesync::Parameters no_address;
        no_address.timeServiceEndpoints.push_back(endpoint(SNTP, ""));
        CHECK(timesync::violation(no_address).has_value(), "an endpoint with no address is refused");

        timesync::Parameters zero_accuracy;
        zero_accuracy.timeServiceEndpoints.push_back(endpoint(SNTP, "time.example.org", 0));
        CHECK(timesync::violation(zero_accuracy).has_value(), "an accuracy of 0 ms is refused");
    }

    /* What is announced. */
    {
        timesync::Parameters p;
        p.timeServiceEndpoints.push_back(endpoint(XSDATE, "https://time.example.org/now", 100));
        p.timeServiceEndpoints.push_back(endpoint(SNTP, "time.example.org"));
        auto model = timesync::model(p);
        CJson json(model->toJSON(false));

        CHECK(json.getObjectItemCaseSensitive("ranTimeTransmitted").isNull(), "ranTimeTransmitted false is left out, absent it is taken to be false");

        CJson endpoints(json.getObjectItemCaseSensitive("timeServiceEndpoints"));
        CHECK(endpoints.isArray() && endpoints.arraySize() == 2, "both endpoints are announced");
        CHECK(string_of(endpoints.index(0), "endpoint") == "https://time.example.org/now" && string_of(endpoints.index(1), "endpoint") == "time.example.org",
              "the endpoints are in the order given, the first with the highest priority");
        CHECK(string_of(endpoints.index(0), "protocolScheme") == XSDATE && string_of(endpoints.index(1), "protocolScheme") == SNTP,
              "protocolScheme is a string, not an array, and carries the scheme given");
        CHECK(endpoints.index(0).getObjectItemCaseSensitive("accuracy").isNumber() && static_cast<int>(CJson(endpoints.index(0).getObjectItemCaseSensitive("accuracy"))) == 100,
              "accuracy is announced when given");
        CHECK(endpoints.index(1).getObjectItemCaseSensitive("accuracy").isNull(), "accuracy is left out when not given, the default of ±1000 ms applies");

        timesync::Parameters sib9;
        sib9.ranTimeTransmitted = true;
        CJson sib9_json(timesync::model(sib9)->toJSON(false));
        CHECK(sib9_json.getObjectItemCaseSensitive("ranTimeTransmitted").boolValue(), "ranTimeTransmitted true is announced");
        CHECK(sib9_json.getObjectItemCaseSensitive("timeServiceEndpoints").isNull(), "no endpoint is announced when none is given");
    }

    /* The description of a Distribution Session. */
    {
        auto method = std::make_shared<reftools::mbsf::DistributionMethod>();
        *method = reftools::mbsf::DistributionMethod::VAL_OBJECT;

        DistributionSessionDesc plain(method, "session1.sdp");
        CHECK(plain.json(false).getObjectItemCaseSensitive("timeSynchronizationParameters").isNull(),
              "with no time synchronisation configured the description has none, SIB9 is then what is signalled");

        timesync::Parameters p;
        p.timeServiceEndpoints.push_back(endpoint(XSDATE, "https://time.example.org/now"));
        DistributionSessionDesc with_time(method, "session2.sdp");
        with_time.setTimeSynchronizationParameters(timesync::model(p));
        CJson json(with_time.json(false));
        CJson time_sync(json.getObjectItemCaseSensitive("timeSynchronizationParameters"));
        CHECK(time_sync.isObject(), "the description carries timeSynchronizationParameters when it is configured");
        CHECK(string_of(time_sync.getObjectItemCaseSensitive("timeServiceEndpoints").index(0), "protocolScheme") == XSDATE,
              "protocolScheme is still a string once the parameters are in the description");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
