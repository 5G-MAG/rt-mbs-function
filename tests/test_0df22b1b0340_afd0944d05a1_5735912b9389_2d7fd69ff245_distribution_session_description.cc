/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Distribution Session Description that is made of a provisioned Distribution Session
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

/* Cases 5735912b9389 (the distribution method of the description), 2d7fd69ff245 (the features that the description gives for the consumption of the session),
 * 0df22b1b0340 (a Baseline session may omit conformanceProfiles) and afd0944d05a1 (the session conforms to every profile that is listed).
 *
 * DistributionSessionInfo::populateDistributionSessionDesc() makes the description of the provisioned Distribution Session K1 of an Ingest Session. The operator
 * lists the conformance profiles (mbsf.conformanceProfiles), none of which stands for the Baseline profile.
 *
 * TS 26.502 V19.6.0 Table 4.5.8-1: "Distribution method | 1..1 | MBS Application Provider | The distribution method (as defined in clause 6) of the MBS Distribution Session from which this announcement is derived."
 * TS 26.517 V19.3.0 clause 12.1: "MBS Distribution Sessions are characterized by features that are required for the consumption of the MBS Distribution Session. An MBS Client needs to support all features of the MBS Distribution Session in order to consume the MBS Distribution Session."
 * TS 26.517 V19.3.0 clause 12.3: "MBS Distribution Sessions conforming to the Baseline MBS Distribution Session Profile defined in clause 12.4 may omit the conformanceProfiles property."
 * TS 26.517 V19.3.0 clause 12.3: "The MBS Distribution Session shall conform to every profile listed."
 *
 * The OpenAPI of TS 26.517 (DistributionSessionDescription) has conformanceProfiles with at least one item, so the property is left out, not empty. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <mutex>
#include <string>

#include "DistributionSessionDesc.hh"
#include "DistributionSessionInfo.hh"
#include "openapi/model/CJson.hh"

#include "AppContextTestSupport.hh"

using fiveg_mag_reftools::CJson;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static CJson member(const CJson &object, const char *name)
{
    for (std::size_t i = 0; i < object.arraySize(); i++) {
        const char *key = object.index(i).key();
        if (key && std::string(key) == name) return object.index(i);
    }
    return CJson::Null;
}

static bool has_key(const CJson &object, const char *name)
{
    for (std::size_t i = 0; i < object.arraySize(); i++) {
        const char *key = object.index(i).key();
        if (key && std::string(key) == name) return true;
    }
    return false;
}

static std::string object_session()
{
    return std::string("{\"mbsDistSessState\":\"INACTIVE\",\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\",") +
           "\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\"," +
           "\"objIngUri\":\"http://media-origin-server:8080/\",\"objAcqIds\":[\"a.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}}";
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char *const *)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);

    CJson session_json(CJson::parse(object_session()));
    MBSF_NAMESPACE::DistributionSessionInfo info(session_json, true);

    /* No profile is listed: the description states the distribution method and where its Session Description is, and no conformanceProfiles. */
    {
        const auto description = info.populateDistributionSessionDesc("ing-1", "K1", false);
        CHECK(description != nullptr, "2d7fd69ff245 a description is made of the provisioned Distribution Session");
        if (description) {
            const CJson json(description->json(false));
            const CJson method(member(json, "distributionMethod"));
            CHECK(method.isString() && std::string(method.stringValue()) == "OBJECT", "5735912b9389 the distribution method of the description is the one of the provisioned session");
            const CJson locator(member(json, "sessionDescriptionLocator"));
            CHECK(locator.isString() && std::string(locator.stringValue()) == "K1.sdp", "2d7fd69ff245 the description says where the Session Description of the session is");
            CHECK(has_key(json, "applicationServiceDescriptions"), "2d7fd69ff245 the description gives the Application Services of the session, which its object acquisition identifiers are");
            CHECK(!has_key(json, "conformanceProfiles"), "0df22b1b0340 afd0944d05a1 a session of the Baseline profile has no conformanceProfiles property, which is not an empty list");
        }
    }

    /* Profiles are listed by the operator: the description lists every one of them, in the order given. */
    {
        const auto context = MBSF_NAMESPACE::App::self().context();
        context->conformanceProfiles = { "urn:3GPP:26517:17:baseline", "urn:example:profile:extra" };
        const auto description = info.populateDistributionSessionDesc("ing-1", "K1", false);
        CHECK(description != nullptr, "afd0944d05a1 a description is made when profiles are listed");
        if (description) {
            const CJson json(description->json(false));
            const CJson profiles(member(json, "conformanceProfiles"));
            CHECK(profiles.isArray() && profiles.arraySize() == 2, "afd0944d05a1 every profile that is listed is in the description");
            if (profiles.isArray() && profiles.arraySize() == 2) {
                CHECK(profiles.index(0).isString() && std::string(profiles.index(0).stringValue()) == "urn:3GPP:26517:17:baseline" &&
                      profiles.index(1).isString() && std::string(profiles.index(1).stringValue()) == "urn:example:profile:extra",
                      "afd0944d05a1 the profiles are the identifiers that the operator listed");
            }
        }
        context->conformanceProfiles.clear();
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
