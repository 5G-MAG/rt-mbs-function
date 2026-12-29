/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the repair base URLs of the Object Distribution Data at Nmb2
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

/* Case f03a40022abb, the MBS AS ingest endpoint that the MBSF includes in the configuration it gives the MBSTF at Nmb2.
 *
 * TS 26.502 V19.6.0 clause 4.3.4: “The MBS AS ingest endpoint is included in the configuration provided to the MBSTF at reference point Nmb2.”
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.5-1: “It contains an endpoint on the MBS AS to which objects ingested by the MBSTF are additionally pushed. This attribute may only be present when object repair is provisioned for this MBS Distribution Session with push-based ingest by the MBS AS.”
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.5-1: “It contains an endpoint on the MBSTF from which objects are additionally made available to the MBS AS.”
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.5-1: “"objRepairExpBaseUrl" attribute and "objRepairIngestBaseUrl" attribute are mutually exclusive as specified in 3GPP TS 26.502 [17].”
 *
 * objrepairingest::forRequest() gives the URLs that go into a request: the ingest URL of the operator for a Distribution Session that object repair is provisioned for, and
 * then no exposure URL; otherwise the exposure URL that the MBSTF answered, which the MBSF gives back when it replaces the whole document (the replace dropped it before).
 * The MBS AS to push to is not further defined by the specifications, so it is a setting of the operator, mbsf.objectRepairParameters.mbsAsIngestBaseUrl, and a value
 * that cannot be a base URL is not used. */

#include <cstdio>
#include <optional>
#include <string>

#include "ObjRepairIngestRules.hh"

namespace ri = com::fiveg_mag::ref_tools::mbsf::objrepairingest;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("FAIL: %s failed.\n", what.c_str());
    }
}

int main()
{
    const std::string ingest("https://mbs-as.example/ingest");
    const std::string exposure("https://mbstf.example/repair/exposure");

    check(ri::validBaseUrl("https://mbs-as.example/ingest") && ri::validBaseUrl("http://10.0.0.7:8080/") && ri::validBaseUrl("https://[2001:db8::7]:8443/ingest"),
          "an absolute http or https URL with a host is a base URL");
    check(!ri::validBaseUrl("") && !ri::validBaseUrl("mbs-as.example/ingest") && !ri::validBaseUrl("ftp://mbs-as.example/ingest") && !ri::validBaseUrl("/ingest"),
          "a relative reference or another scheme is not");
    check(!ri::validBaseUrl("https://") && !ri::validBaseUrl("https:///ingest") && !ri::validBaseUrl("https://:8080/ingest"), "nor is one without a host");
    check(!ri::validBaseUrl("https://mbs-as.example/ingest?x=1") && !ri::validBaseUrl("https://mbs-as.example/ingest#top") && !ri::validBaseUrl("https://mbs-as.example/in gest"),
          "nor is one with a query, a fragment or a space");

    ri::Urls urls = ri::forRequest(ingest, true, std::nullopt);
    check(urls.ingest && *urls.ingest == ingest && !urls.exposure, "8dd0ad476b39 the ingest URL of the operator goes for a session that object repair is provisioned for, and no exposure URL");
    urls = ri::forRequest(ingest, false, std::nullopt);
    check(!urls.ingest && !urls.exposure, "8dd0ad476b39 it does not go for a session that object repair is not provisioned for");
    urls = ri::forRequest(std::nullopt, true, std::nullopt);
    check(!urls.ingest && !urls.exposure, "with no setting, none goes");
    urls = ri::forRequest(std::string("not a url"), true, std::nullopt);
    check(!urls.ingest, "a setting that is not a base URL is not sent");

    urls = ri::forRequest(ingest, true, exposure);
    check(urls.ingest && *urls.ingest == ingest && !urls.exposure, "the two are never given together: the ingest URL wins, as the MBSTF refuses both");
    urls = ri::forRequest(std::nullopt, true, exposure);
    check(!urls.ingest && urls.exposure && *urls.exposure == exposure, "the exposure URL that the MBSTF answered is given back on a whole-document update");
    urls = ri::forRequest(std::nullopt, false, exposure);
    check(!urls.ingest && urls.exposure && *urls.exposure == exposure, "also when the MBSF itself does not provision object repair for the session");
    urls = ri::forRequest(std::string("not a url"), true, exposure);
    check(!urls.ingest && urls.exposure && *urls.exposure == exposure, "and when the setting is unusable the MBSTF's own URL is kept");
    urls = ri::forRequest(std::nullopt, true, std::string());
    check(!urls.exposure, "an empty exposure URL is not given back");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
