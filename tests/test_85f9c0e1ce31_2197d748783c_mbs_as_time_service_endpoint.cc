/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the time service endpoint of the MBS AS that an announcement carries by default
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

/* Cases 85f9c0e1ce31 and 2197d748783c, the time service endpoint that the MBSF announces when the operator has not listed one.
 *
 * TS 26.502 V19.6.0 clause 4.2.7: “The MBS AS hosts a time service.”
 * TS 26.502 V19.6.0 clause 4.2.7: “At least one of the two above options shall be provided by the network.”
 * TS 26.502 V19.6.0 clause 4.2.7: “The timing source in the MBS AS shall be time-synchronized to the same wallclock time as used for NR SIB9 information.”
 * TS 26.517 V19.3.0 clause 5.2.11: “Each entry in timeServiceEndpoints describes a time service hosted by the MBS AS using the parameters in table 5.2.11-2 below.”
 * TS 26.517 V19.3.0 clause 5.2.11: “In this case, the timeServiceEndpoints attribute shall be present and shall contain at least one entry.”
 * TS 26.517 V19.3.0 clause C.3: “The time service endpoint indicates an HTTP URL of a resource representation of the current date–time.”
 *
 * The MBS AS co-located with the MBSTF answers a GET of /time on its address with the UTC date and time as an xs:dateTime, the representation of the scheme
 * urn:mpeg:dash:utc:http-xsdate:2014. The MBSF knows that address when mbsf.objectRepairParameters says the MBS AS is the one co-located with the MBSTF
 * (hostedBy: mbstf), and then announces the endpoint without the operator listing it. An endpoint that the operator lists is the operator's own choice and is
 * kept as it is; an operator who says that SIB9 is transmitted and lists none relies on SIB9, whose wallclock the MBS AS time source is only required to match
 * where both are offered, which the MBSF cannot know of an MBS AS clock. timesync::mbsAsTimeService() finds the endpoint and timesync::announced() decides
 * what is announced. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "TimeSyncParameters.hh"
#include "openapi/model/CJson.hh"

using fiveg_mag_reftools::CJson;
namespace timesync = com::fiveg_mag::ref_tools::mbsf::timesync;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static const char *SNTP = "urn:mpeg:dash:utc:sntp:2014";
static const char *XSDATE = "urn:mpeg:dash:utc:http-xsdate:2014";

static timesync::Endpoint endpoint(const std::string &scheme, const std::string &address)
{
    timesync::Endpoint e;
    e.protocolScheme = scheme;
    e.endpoint = address;
    return e;
}

static std::string string_of(const CJson &json, const char *name)
{
    CJson member(json.getObjectItemCaseSensitive(name));
    return member.isString() ? std::string(member) : std::string("<not a string>");
}

int main(int, char *[])
{
    /* Where the MBS AS is the one co-located with the MBSTF its address is known, and its time service is the /time of that address. */
    {
        auto found = timesync::mbsAsTimeService(true, std::string("http://as.example:8081"));
        CHECK(found.has_value() && found->endpoint == "http://as.example:8081/time", "the time service is /time on the address of the MBS AS");
        CHECK(found.has_value() && found->protocolScheme == XSDATE, "its scheme is the HTTP one, the representation the MBS AS answers with");
        CHECK(found.has_value() && !found->accuracy.has_value(), "no accuracy is claimed for the clock of the host, the default of ±1000 ms applies");
        CHECK(found.has_value() && timesync::isTimingScheme(found->protocolScheme), "the scheme is a term of the controlled vocabulary");

        auto slash = timesync::mbsAsTimeService(true, std::string("https://as.example/"));
        CHECK(slash.has_value() && slash->endpoint == "https://as.example/time", "a trailing slash of the address does not double in the URL");

        auto prefix = timesync::mbsAsTimeService(true, std::string("https://as.example/mbs-as//"));
        CHECK(prefix.has_value() && prefix->endpoint == "https://as.example/mbs-as/time", "a path prefix of the address is kept");
    }

    /* Otherwise the MBSF does not know where a time service is. */
    {
        CHECK(!timesync::mbsAsTimeService(false, std::string("http://as.example:8081")).has_value(),
              "another MBS AS is not known to host a time service");
        CHECK(!timesync::mbsAsTimeService(true, std::nullopt).has_value(), "with no address configured there is no endpoint");
        CHECK(!timesync::mbsAsTimeService(true, std::string("ftp://as.example")).has_value(), "an address that is not an HTTP URL has no HTTP time service");
        CHECK(!timesync::mbsAsTimeService(true, std::string("http://")).has_value(), "an address with no host has no time service");
    }

    /* What is announced. */
    {
        const auto derived = timesync::mbsAsTimeService(true, std::string("http://as.example:8081"));

        auto nothing_configured = timesync::announced(std::nullopt, derived);
        CHECK(nothing_configured.has_value() && nothing_configured->timeServiceEndpoints.size() == 1 && nothing_configured->timeServiceEndpoints[0].endpoint == "http://as.example:8081/time",
              "with nothing configured the time service of the MBS AS is announced");
        CHECK(nothing_configured.has_value() && !nothing_configured->ranTimeTransmitted && !timesync::violation(*nothing_configured).has_value(),
              "SIB9 is not claimed, and the announcement is one that the clause accepts");
        CJson json(timesync::model(nothing_configured.value_or(timesync::Parameters()))->toJSON(false));
        CHECK(json.getObjectItemCaseSensitive("ranTimeTransmitted").isNull(), "ranTimeTransmitted is left out, absent it is taken to be false");
        CHECK(string_of(json.getObjectItemCaseSensitive("timeServiceEndpoints").index(0), "protocolScheme") == XSDATE &&
              string_of(json.getObjectItemCaseSensitive("timeServiceEndpoints").index(0), "endpoint") == "http://as.example:8081/time",
              "the announced endpoint carries the scheme and the URL");

        CHECK(!timesync::announced(std::nullopt, std::nullopt).has_value(), "with nothing configured and no MBS AS known nothing is announced, SIB9 is what is signalled");

        timesync::Parameters listed;
        listed.timeServiceEndpoints.push_back(endpoint(SNTP, "time.example.org"));
        auto kept = timesync::announced(listed, derived);
        CHECK(kept.has_value() && kept->timeServiceEndpoints.size() == 1 && kept->timeServiceEndpoints[0].endpoint == "time.example.org",
              "the endpoints the operator lists are announced as they are, the MBS AS is not added to them");

        timesync::Parameters sib9;
        sib9.ranTimeTransmitted = true;
        auto sib9_only = timesync::announced(sib9, derived);
        CHECK(sib9_only.has_value() && sib9_only->ranTimeTransmitted && sib9_only->timeServiceEndpoints.empty(),
              "an operator who relies on SIB9 and lists no endpoint has none announced");

        timesync::Parameters no_sib9;
        auto filled = timesync::announced(no_sib9, derived);
        CHECK(filled.has_value() && !filled->ranTimeTransmitted && filled->timeServiceEndpoints.size() == 1 && !timesync::violation(*filled).has_value(),
              "without SIB9 and with no endpoint listed the MBS AS time service is the one endpoint, and it is accepted");
        auto unfilled = timesync::announced(no_sib9, std::nullopt);
        CHECK(unfilled.has_value() && timesync::violation(*unfilled).has_value(),
              "without SIB9, with no endpoint listed and no MBS AS known there is still no announcement that can be made");
    }

    /* The configuration is read before the MBS AS is known to the check, so the number of endpoints can be left for later. */
    {
        timesync::Parameters no_sib9;
        CHECK(timesync::violation(no_sib9).has_value(), "no SIB9 and no endpoint is refused");
        CHECK(!timesync::violation(no_sib9, true).has_value(), "no SIB9 and no endpoint is not refused yet when the endpoint may follow");

        timesync::Parameters bad;
        bad.timeServiceEndpoints.push_back(endpoint("urn:mpeg:dash:utc:ntp:2014", "time.example.org"));
        CHECK(timesync::violation(bad, true).has_value(), "a scheme outside the vocabulary is refused whenever the endpoints are checked");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
