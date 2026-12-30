/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: one Application Service Description for each Distribution Session Description, unit test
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

/* Case cf253ebc0ef1. A Distribution Session Description has at most one Application Service Description in this release. The MBSF announced one for each object
 * acquisition identifier that names an Application Service Entry Point document, so a session provisioned with two documents (a DASH MPD and an HLS playlist) was
 * announced with two, which the release does not permit. It now announces the first one, in the order that the Application Provider gave the identifiers, so the
 * rule that the MBS Client selects among several on a distinct MIME content type has nothing to select among.
 *
 * TS 26.517 V19.3.0 clause 5.1.1: “- Each Distribution Session Description object may include zero or more alternative Application Service Description object, optionally referencing an Application Service Entry Point document (e.g. a DASH MPD, HLS Master Playlist or HTML document) which describes the root of the Application Service associated with this MBS Distribution Session. When multiple Application Service Entry Point documents are referenced by the same Distribution Session Description (not permitted in this release), an MBS Client shall select only one on the basis of a distinct MIME content type indicated in the Application Service Description object.”
 * TS 26.517 V19.3.0 Table 5.2.4-1: “applicationServiceDescriptions | array(ApplicationServiceDescription) | O | 1..1 | If present, an array containing a set of one or more Application Service Descriptions for the MBS User Service (see clause 5.2.6 and text below this table).”
 *
 * The first rows run entrypoint::announced() on its own; the last ones make the description of a provisioned Distribution Session with DistributionSessionInfo::populateDistributionSessionDesc(). */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "ApplicationServiceEntryPointRules.hh"
#include "DistributionSessionDesc.hh"
#include "DistributionSessionInfo.hh"
#include "openapi/model/CJson.hh"

#include "AppContextTestSupport.hh"

using fiveg_mag_reftools::CJson;
using namespace com::fiveg_mag::ref_tools::mbsf;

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

/* An OBJECT Distribution Session of the operating mode \p mode whose object acquisition identifiers are \p ids (JSON text of the array's members). */
static std::string object_session(const std::string &mode, const std::string &ids)
{
    return std::string("{\"mbsDistSessState\":\"INACTIVE\",\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\",") +
           "\"objDistrInfo\":{\"operatingMode\":\"" + mode + "\",\"objAcqMethod\":\"PULL\"," +
           "\"objIngUri\":\"http://media-origin-server:8080/\",\"objAcqIds\":[" + ids + "],\"objDistrUri\":\"http://localhost:8081/\"}}";
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char *const *)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);

    /* The rule on its own. */
    {
        const std::vector<std::string> ids{"manifest.mpd", "alt/master.m3u8", "index.html"};
        const auto members = entrypoint::announced(true, "http://mbstf.example/live/", ids);
        CHECK(members.size() == 1, "cf253ebc0ef1 a streaming session with three entry point documents has one member of the array, not one for each");
        CHECK(members.size() == 1 && members[0].locator == "http://mbstf.example/live/manifest.mpd" && members[0].contentType == "application/dash+xml",
              "cf253ebc0ef1 the member is the first document of the identifiers, with its own type");
    }
    {
        /* A first identifier that is no entry point format is not a candidate: the member is the first document that has a format. */
        const std::vector<std::string> ids{"data.bin", "alt/master.m3u8", "manifest.mpd"};
        const auto members = entrypoint::announced(true, "http://mbstf.example/live/", ids);
        CHECK(members.size() == 1 && members[0].locator == "http://mbstf.example/live/alt/master.m3u8" && members[0].contentType == "application/vnd.apple.mpegurl",
              "cf253ebc0ef1 an identifier of an unknown format is passed over: the member is the first document of a known format");
    }
    {
        const auto members = entrypoint::announced(true, "http://mbstf.example/live/", {"manifest.mpd"});
        CHECK(members.size() == 1 && members[0].locator == "http://mbstf.example/live/manifest.mpd", "cf253ebc0ef1 the usual session, with one identifier, still has its member");
    }

    /* The description of a provisioned Distribution Session. */
    {
        CJson session_json(CJson::parse(object_session("STREAMING", "\"a.mpd\",\"b.m3u8\"")));
        MBSF_NAMESPACE::DistributionSessionInfo info(session_json, true);
        const auto description = info.populateDistributionSessionDesc("ing-1", "K1", false);
        CHECK(description != nullptr, "cf253ebc0ef1 a description is made of the Distribution Session that has two entry point documents");
        if (description) {
            const CJson json(description->json(false));
            const CJson apps(member(json, "applicationServiceDescriptions"));
            CHECK(apps.isArray() && apps.arraySize() == 1, "cf253ebc0ef1 the Distribution Session Description of a session with two entry point documents has one Application Service Description");
            if (apps.isArray() && apps.arraySize() == 1) {
                const CJson app(apps.index(0));
                const CJson locator(member(app, "entryPointLocator")), type(member(app, "contentType"));
                CHECK(locator.isString() && std::string(locator.stringValue()) == "http://localhost:8081/a.mpd" && type.isString() && std::string(type.stringValue()) == "application/dash+xml",
                      "cf253ebc0ef1 it is the first document the Application Provider gave, with the type of that document");
            }
        }
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
